#include "gpu_hsv_detector.hpp"

#include <d3d11.h>
#include <d3dcompiler.h>

#include <algorithm>
#include <cstring>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "d3dcompiler.lib")

namespace mousebot {

// HLSL compute shader: BGR→HSV conversion + range check.
// Each thread processes one pixel. Input is a R8G8B8A8 texture (BGR packed as
// RGBA with A=0), output is a uint buffer (0 or 255 per pixel).
static const char* const kHlslSource = R"(
// Constant buffer: up to 4 HSV ranges
cbuffer CbParams : register(b0) {
    uint4 ranges[4]; // x=h_min|(h_max<<8)|(s_min<<16)|(s_max<<24)
                     // y=v_min|(v_max<<8)|(range_count_in_first_only<<16)
    uint2 dimensions; // x=width, y=height
};

Texture2D<uint4> texInput : register(t0); // R8G8B8A8_UINT
RWBuffer<uint> bufOutput : register(u0);

// OpenCV-compatible integer BGR→HSV (H: 0..179, S: 0..255, V: 0..255)
void bgr_to_hsv(uint b, uint g, uint r, out uint h, out uint s, out uint v) {
    uint vmax = max(r, max(g, b));
    uint vmin = min(r, min(g, b));
    uint diff = vmax - vmin;

    v = vmax;
    if (diff == 0) {
        s = 0;
        h = 0;
        return;
    }

    s = (diff * 255 + vmax / 2) / max(1, vmax);

    int delta;
    int base;
    if (vmax == r) {
        delta = (int)g - (int)b;
        base = 0;
    } else if (vmax == g) {
        delta = (int)b - (int)r;
        base = 60;
    } else {
        delta = (int)r - (int)g;
        base = 120;
    }

    int h_off = (delta * 30 + (delta >= 0 ? (int)diff / 2 : -(int)diff / 2)) / max(1, (int)diff);
    int hue = base + h_off;
    if (hue < 0) hue += 180;
    if (hue >= 180) hue -= 180;
    h = (uint)hue;
}

[numthreads(256, 1, 1)]
void CSMain(uint3 dtid : SV_DispatchThreadID) {
    uint idx = dtid.x;
    uint w = dimensions.x;
    uint h = dimensions.y;
    if (idx >= w * h) {
        return;
    }

    uint px = idx % w;
    uint py = idx / w;
    uint4 pixel = texInput.Load(int3(px, py, 0)); // R=B, G=G, B=R, A=0

    uint hv, sv, vv;
    bgr_to_hsv(pixel.r, pixel.g, pixel.b, hv, sv, vv);

    uint range_count = (ranges[0].y >> 16) & 0xFF;
    bool match = false;

    [unroll]
    for (uint i = 0; i < 4; i++) {
        if (i >= range_count) break;
        uint h_min = ranges[i].x & 0xFF;
        uint h_max = (ranges[i].x >> 8) & 0xFF;
        uint s_min = (ranges[i].x >> 16) & 0xFF;
        uint s_max = (ranges[i].x >> 24) & 0xFF;
        uint v_min = ranges[i].y & 0xFF;
        uint v_max = (ranges[i].y >> 8) & 0xFF;

        if (hv >= h_min && hv <= h_max &&
            sv >= s_min && sv <= s_max &&
            vv >= v_min && vv <= v_max) {
            match = true;
        }
    }

    bufOutput[idx] = match ? 255 : 0;
}
)";

GpuHsvDetector::GpuHsvDetector() = default;

GpuHsvDetector::~GpuHsvDetector() {
    release_all();
}

bool GpuHsvDetector::init() {
    if (ready_) return true;

    // Create compute-only D3D11 device (no HWND, no swap chain)
    D3D_FEATURE_LEVEL feature_levels[] = {D3D_FEATURE_LEVEL_11_0};
    D3D_FEATURE_LEVEL achieved_level;
    UINT flags = 0;
#ifdef _DEBUG
    flags |= D3D11_CREATE_DEVICE_DEBUG;
#endif

    HRESULT hr = D3D11CreateDevice(
        nullptr,                    // default adapter
        D3D_DRIVER_TYPE_HARDWARE,
        nullptr,                    // no software rasterizer
        flags,
        feature_levels, 1,
        D3D11_SDK_VERSION,
        &device_, &achieved_level, &ctx_);

    if (FAILED(hr)) {
        error_ = "D3D11CreateDevice failed (no DX11 GPU?)";
        return false;
    }

    // Compile compute shader from embedded HLSL
    ID3DBlob* blob = nullptr;
    ID3DBlob* err_blob = nullptr;
    hr = D3DCompile(
        kHlslSource, strlen(kHlslSource),
        "gpu_hsv.hlsl", nullptr, nullptr,
        "CSMain", "cs_5_0",
        D3DCOMPILE_OPTIMIZATION_LEVEL3, 0,
        &blob, &err_blob);

    if (FAILED(hr)) {
        error_ = "HLSL compile failed";
        if (err_blob) {
            error_ += ": ";
            error_ += static_cast<const char*>(err_blob->GetBufferPointer());
            err_blob->Release();
        }
        return false;
    }
    if (err_blob) err_blob->Release();

    hr = device_->CreateComputeShader(
        blob->GetBufferPointer(), blob->GetBufferSize(), nullptr, &shader_);
    blob->Release();

    if (FAILED(hr)) {
        error_ = "CreateComputeShader failed";
        return false;
    }

    // Constant buffer for HSV ranges + dimensions
    D3D11_BUFFER_DESC cbd = {};
    cbd.ByteWidth = 48; // 4 * uint4 (32 bytes) + uint2 padded to 48 (3 * 16-byte alignment)
    cbd.Usage = D3D11_USAGE_DYNAMIC;
    cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    hr = device_->CreateBuffer(&cbd, nullptr, &cb_params_);
    if (FAILED(hr)) {
        error_ = "CreateBuffer(CB) failed";
        return false;
    }

    ready_ = true;
    error_.clear();
    return true;
}

bool GpuHsvDetector::ensure_resources(int width, int height) {
    if (alloc_w_ == width && alloc_h_ == height) return true;

    release_resources();

    HRESULT hr;
    const UINT total = static_cast<UINT>(width) * static_cast<UINT>(height);

    // Staging texture for CPU→GPU upload (BGR data packed as R8G8B8A8)
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = width;
    td.Height = height;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UINT;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_STAGING;
    td.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    hr = device_->CreateTexture2D(&td, nullptr, &tex_input_);
    if (FAILED(hr)) return false;

    // GPU-side input texture (DEFAULT, bindable as SRV)
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    td.CPUAccessFlags = 0;
    hr = device_->CreateTexture2D(&td, nullptr, &tex_input_gpu_);
    if (FAILED(hr)) return false;

    D3D11_SHADER_RESOURCE_VIEW_DESC srvd = {};
    srvd.Format = DXGI_FORMAT_R8G8B8A8_UINT;
    srvd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvd.Texture2D.MipLevels = 1;
    hr = device_->CreateShaderResourceView(tex_input_gpu_, &srvd, &srv_input_);
    if (FAILED(hr)) return false;

    // Output buffer (uint per pixel, UAV)
    D3D11_BUFFER_DESC bd = {};
    bd.ByteWidth = total * sizeof(UINT);
    bd.Usage = D3D11_USAGE_DEFAULT;
    bd.BindFlags = D3D11_BIND_UNORDERED_ACCESS;
    bd.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS;
    hr = device_->CreateBuffer(&bd, nullptr, &buf_output_);
    if (FAILED(hr)) return false;

    D3D11_UNORDERED_ACCESS_VIEW_DESC uavd = {};
    uavd.Format = DXGI_FORMAT_R32_TYPELESS;
    uavd.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
    uavd.Buffer.FirstElement = 0;
    uavd.Buffer.NumElements = total;
    uavd.Buffer.Flags = D3D11_BUFFER_UAV_FLAG_RAW;
    hr = device_->CreateUnorderedAccessView(buf_output_, &uavd, &uav_output_);
    if (FAILED(hr)) return false;

    // Readback staging buffer (CPU-readable)
    bd.Usage = D3D11_USAGE_STAGING;
    bd.BindFlags = 0;
    bd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    bd.MiscFlags = 0;
    hr = device_->CreateBuffer(&bd, nullptr, &buf_readback_);
    if (FAILED(hr)) return false;

    alloc_w_ = width;
    alloc_h_ = height;
    return true;
}

void GpuHsvDetector::release_resources() {
    if (buf_readback_) { buf_readback_->Release(); buf_readback_ = nullptr; }
    if (uav_output_) { uav_output_->Release(); uav_output_ = nullptr; }
    if (buf_output_) { buf_output_->Release(); buf_output_ = nullptr; }
    if (srv_input_) { srv_input_->Release(); srv_input_ = nullptr; }
    if (tex_input_gpu_) { tex_input_gpu_->Release(); tex_input_gpu_ = nullptr; }
    if (tex_input_) { tex_input_->Release(); tex_input_ = nullptr; }
    alloc_w_ = 0;
    alloc_h_ = 0;
}

void GpuHsvDetector::release_all() {
    release_resources();
    if (cb_params_) { cb_params_->Release(); cb_params_ = nullptr; }
    if (shader_) { shader_->Release(); shader_ = nullptr; }
    if (ctx_) { ctx_->Release(); ctx_ = nullptr; }
    if (device_) { device_->Release(); device_ = nullptr; }
    ready_ = false;
}

bool GpuHsvDetector::detect_mask(const uint8_t* bgr, int width, int height,
                                  const std::vector<HsvRange>& ranges,
                                  uint8_t* out_mask) {
    if (!ready_ || !bgr || width <= 0 || height <= 0 || ranges.empty()) return false;

    if (!ensure_resources(width, height)) return false;

    const UINT total = static_cast<UINT>(width) * static_cast<UINT>(height);
    HRESULT hr;

    // 1. Upload BGR data to staging texture (pack B,G,R → R,G,B,A=0 as R8G8B8A8)
    D3D11_MAPPED_SUBRESOURCE mapped;
    hr = ctx_->Map(tex_input_, 0, D3D11_MAP_WRITE, 0, &mapped);
    if (FAILED(hr)) return false;

    for (int y = 0; y < height; ++y) {
        const uint8_t* src_row = bgr + y * width * 3;
        uint8_t* dst_row = static_cast<uint8_t*>(mapped.pData) + y * mapped.RowPitch;
        for (int x = 0; x < width; ++x) {
            dst_row[x * 4 + 0] = src_row[x * 3 + 0]; // B → R channel
            dst_row[x * 4 + 1] = src_row[x * 3 + 1]; // G → G channel
            dst_row[x * 4 + 2] = src_row[x * 3 + 2]; // R → B channel
            dst_row[x * 4 + 3] = 0;
        }
    }
    ctx_->Unmap(tex_input_, 0);

    // Copy staging → GPU texture
    ctx_->CopyResource(tex_input_gpu_, tex_input_);

    // 2. Update constant buffer with HSV ranges + dimensions
    hr = ctx_->Map(cb_params_, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
    if (FAILED(hr)) return false;

    // Layout: 4 × uint4 (ranges) + uint2 (dimensions) + padding
    // Total: 48 bytes = 3 × 16-byte slots
    struct alignas(16) CbData {
        uint32_t ranges[4][4]; // [i][0]=packed_hs, [i][1]=packed_v_count
        uint32_t dim_w;
        uint32_t dim_h;
        uint32_t pad[2];
    };

    CbData cb = {};
    int range_count = std::min(static_cast<int>(ranges.size()), 4);
    for (int i = 0; i < range_count; ++i) {
        const auto& rg = ranges[i];
        cb.ranges[i][0] = static_cast<uint32_t>(rg.h_min)
                        | (static_cast<uint32_t>(rg.h_max) << 8)
                        | (static_cast<uint32_t>(rg.s_min) << 16)
                        | (static_cast<uint32_t>(rg.s_max) << 24);
        uint32_t y_val = static_cast<uint32_t>(rg.v_min)
                       | (static_cast<uint32_t>(rg.v_max) << 8);
        if (i == 0) y_val |= (static_cast<uint32_t>(range_count) << 16);
        cb.ranges[i][1] = y_val;
        cb.ranges[i][2] = 0;
        cb.ranges[i][3] = 0;
    }
    cb.dim_w = static_cast<uint32_t>(width);
    cb.dim_h = static_cast<uint32_t>(height);
    std::memcpy(mapped.pData, &cb, sizeof(cb));
    ctx_->Unmap(cb_params_, 0);

    // 3. Dispatch compute shader
    ctx_->CSSetShader(shader_, nullptr, 0);
    ctx_->CSSetConstantBuffers(0, 1, &cb_params_);
    ctx_->CSSetShaderResources(0, 1, &srv_input_);
    ctx_->CSSetUnorderedAccessViews(0, 1, &uav_output_, nullptr);

    UINT groups = (total + 255) / 256;
    ctx_->Dispatch(groups, 1, 1);

    // Unbind
    ID3D11UnorderedAccessView* null_uav = nullptr;
    ID3D11ShaderResourceView* null_srv = nullptr;
    ctx_->CSSetUnorderedAccessViews(0, 1, &null_uav, nullptr);
    ctx_->CSSetShaderResources(0, 1, &null_srv);

    // 4. Readback mask from GPU
    ctx_->CopyResource(buf_readback_, buf_output_);

    hr = ctx_->Map(buf_readback_, 0, D3D11_MAP_READ, 0, &mapped);
    if (FAILED(hr)) return false;

    // Convert uint32 (0 or 255) → uint8
    const uint32_t* gpu_mask = static_cast<const uint32_t*>(mapped.pData);
    for (UINT i = 0; i < total; ++i) {
        out_mask[i] = static_cast<uint8_t>(gpu_mask[i]);
    }
    ctx_->Unmap(buf_readback_, 0);

    return true;
}

} // namespace mousebot

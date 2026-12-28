#pragma once

#include "config.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11ComputeShader;
struct ID3D11Buffer;
struct ID3D11Texture2D;
struct ID3D11ShaderResourceView;
struct ID3D11UnorderedAccessView;

namespace mousebot {

// GPU-accelerated BGR→HSV range check using DirectCompute (D3D11 Compute Shader).
//
// Creates its own D3D11 device (compute-only, no swap chain) so it can run on
// the detect thread without touching the UI's device.
//
// Trade-off: for small ROIs (< ~400×400) the PCIe upload/download + GPU sync
// overhead exceeds the CPU SSE2 path. Enable only when ROI is large or when
// running full-frame detection.
class GpuHsvDetector {
public:
    GpuHsvDetector();
    ~GpuHsvDetector();

    GpuHsvDetector(const GpuHsvDetector&) = delete;
    GpuHsvDetector& operator=(const GpuHsvDetector&) = delete;

    // Try to initialize D3D11 compute device + compile shader.
    // Returns false if GPU compute is unavailable (no D3D11, no CS 5.0).
    bool init();

    bool is_ready() const { return ready_; }
    const std::string& error() const { return error_; }

    // Run BGR→HSV + range check on GPU. Writes 0/255 mask into out_mask.
    // out_mask must be pre-sized to width*height.
    // Returns true on success, false on GPU error (caller should fall back to CPU).
    bool detect_mask(const uint8_t* bgr, int width, int height,
                     const std::vector<HsvRange>& ranges,
                     uint8_t* out_mask);

private:
    bool ready_ = false;
    std::string error_;
    int alloc_w_ = 0;
    int alloc_h_ = 0;

    // D3D11 objects (stored as raw pointers, released in destructor)
    ID3D11Device* device_ = nullptr;
    ID3D11DeviceContext* ctx_ = nullptr;
    ID3D11ComputeShader* shader_ = nullptr;

    // Per-frame GPU resources (resized as needed)
    ID3D11Buffer* cb_params_ = nullptr;       // constant buffer: HSV ranges
    ID3D11Texture2D* tex_input_ = nullptr;    // staging texture for BGR upload
    ID3D11Texture2D* tex_input_gpu_ = nullptr;// GPU-side input (DEFAULT usage)
    ID3D11ShaderResourceView* srv_input_ = nullptr;
    ID3D11Buffer* buf_output_ = nullptr;      // UAV output mask (GPU)
    ID3D11UnorderedAccessView* uav_output_ = nullptr;
    ID3D11Buffer* buf_readback_ = nullptr;    // staging buffer for mask download

    bool ensure_resources(int width, int height);
    void release_resources();
    void release_all();
};

} // namespace mousebot

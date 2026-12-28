#include "FFmpegVideoDecoderPlatformHelpers.hpp"

#include <algorithm>
#include <Limelight.h>

#include "AVFrameHolder.hpp"
#include "Settings.hpp"
#include "borealis.hpp"

#if defined(_WIN32) && defined(USE_D3D11_RENDERER)
#include <cstring>
#include <d3d10.h>
extern "C" {
#include <libavutil/hwcontext.h>
#include <libavutil/hwcontext_d3d11va.h>
#include <libavutil/pixdesc.h>
}

#include <borealis/core/application.hpp>
#include <borealis/platforms/driver/d3d11.hpp>
#include <borealis/platforms/sdl/sdl_video.hpp>

namespace ffmpeg::decoder {

namespace {

enum AVPixelFormat selectD3D11HardwareFormat(AVCodecContext* avctx, const enum AVPixelFormat* pix_fmts) {
    auto* state = static_cast<D3D11State*>(avctx->opaque);
    if (state == nullptr) {
        return avcodec_default_get_format(avctx, pix_fmts);
    }

    state->zeroCopyActive = false;

    for (const enum AVPixelFormat* format = pix_fmts; *format != AV_PIX_FMT_NONE; ++format) {
        if (*format != state->hwPixelFormat) {
            continue;
        }

        const int err = configureD3D11FramesContext(*state, avctx, *format);
        if (err >= 0) {
            state->zeroCopyActive = state->deviceSharedWithRenderer;
            return *format;
        }

        char error[AV_ERROR_MAX_STRING_SIZE] = {0};
        brls::Logger::warning("FFmpeg: D3D11 zero-copy surface setup failed - {}",
            av_make_error_string(error, AV_ERROR_MAX_STRING_SIZE, err));

        state->hwPixelFormat = AV_PIX_FMT_NONE;
        av_buffer_unref(&avctx->hw_frames_ctx);
        av_buffer_unref(&avctx->hw_device_ctx);
        break;
    }

    if (state->hwSurfaceFormat != AV_PIX_FMT_NONE) {
        for (const enum AVPixelFormat* format = pix_fmts; *format != AV_PIX_FMT_NONE; ++format) {
            if (*format == state->hwSurfaceFormat) {
                brls::Logger::warning("FFmpeg: Falling back from D3D11 zero-copy to software pixel format {}",
                    av_get_pix_fmt_name(*format));
                return *format;
            }
        }
    }

    for (const enum AVPixelFormat* format = pix_fmts; *format != AV_PIX_FMT_NONE; ++format) {
        const AVPixFmtDescriptor* descriptor = av_pix_fmt_desc_get(*format);
        if (descriptor != nullptr && (descriptor->flags & AV_PIX_FMT_FLAG_HWACCEL) == 0) {
            brls::Logger::warning("FFmpeg: Falling back from D3D11 zero-copy to software pixel format {}",
                av_get_pix_fmt_name(*format));
            return *format;
        }
    }

    return avcodec_default_get_format(avctx, pix_fmts);
}

} // namespace

void resetD3D11State(D3D11State& state) {
    if (state.staging != nullptr) {
        state.staging->Release();
        state.staging = nullptr;
    }
    state.zeroCopyActive = false;
    state.deviceSharedWithRenderer = false;
    state.unavailableReason = nullptr;
    state.hwPixelFormat = AV_PIX_FMT_NONE;
    state.hwSurfaceFormat = AV_PIX_FMT_NONE;
}

// PRISMA!: same job as av_hwframe_transfer_data(), except that an empty Map()
// costs one frame. FFmpeg asserts on it and takes the whole app down, which
// happens when a game starts while the NVIDIA overlay is hooked into Present().
int copyD3D11Frame(D3D11State& state, AVFrame* dst, const AVFrame* src) {
    auto* texture = reinterpret_cast<ID3D11Texture2D*>(src->data[0]);
    if (texture == nullptr) {
        return AVERROR(EINVAL);
    }
    const UINT slice = static_cast<UINT>(reinterpret_cast<intptr_t>(src->data[1]));

    D3D11_TEXTURE2D_DESC desc = {};
    texture->GetDesc(&desc);
    if (desc.Format != DXGI_FORMAT_NV12 && desc.Format != DXGI_FORMAT_P010) {
        return AVERROR(ENOSYS);
    }

    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* context = nullptr;
    texture->GetDevice(&device);
    device->GetImmediateContext(&context);

    int err = 0;
    D3D11_TEXTURE2D_DESC old = {};
    if (state.staging != nullptr) {
        state.staging->GetDesc(&old);
    }
    if (old.Width != desc.Width || old.Height != desc.Height || old.Format != desc.Format) {
        if (state.staging != nullptr) {
            state.staging->Release();
            state.staging = nullptr;
        }
        D3D11_TEXTURE2D_DESC wanted = desc;
        wanted.MipLevels = 1;
        wanted.ArraySize = 1;
        wanted.Usage = D3D11_USAGE_STAGING;
        wanted.BindFlags = 0;
        wanted.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        wanted.MiscFlags = 0;
        if (FAILED(device->CreateTexture2D(&wanted, nullptr, &state.staging))) {
            state.staging = nullptr;
            err = AVERROR(ENOMEM);
        }
    }

    if (err == 0) {
        const int bytes = desc.Format == DXGI_FORMAT_P010 ? 2 : 1;
        const int row = (src->width + 1) / 2 * 2 * bytes;
        D3D11_MAPPED_SUBRESOURCE map = {};
        context->CopySubresourceRegion(state.staging, 0, 0, 0, 0, texture, slice, nullptr);
        const HRESULT hr = context->Map(state.staging, 0, D3D11_MAP_READ, 0, &map);
        if (FAILED(hr) || map.pData == nullptr || map.RowPitch < static_cast<UINT>(row)) {
            brls::Logger::warning("FFmpeg: skipped a frame the GPU returned empty (hr {:#x}, pitch {})",
                static_cast<unsigned>(hr), map.RowPitch);
            err = AVERROR(EAGAIN);
        } else {
            av_frame_unref(dst);
            dst->format = bytes == 2 ? AV_PIX_FMT_P010 : AV_PIX_FMT_NV12;
            dst->width = src->width;
            dst->height = src->height;
            err = av_frame_get_buffer(dst, 0);
            if (err == 0) {
                const auto* luma = static_cast<const uint8_t*>(map.pData);
                const uint8_t* chroma = luma + static_cast<size_t>(map.RowPitch) * desc.Height;
                for (int y = 0; y < src->height; y++) {
                    std::memcpy(dst->data[0] + static_cast<ptrdiff_t>(y) * dst->linesize[0], luma + static_cast<size_t>(y) * map.RowPitch, src->width * bytes);
                }
                for (int y = 0; y < (src->height + 1) / 2; y++) {
                    std::memcpy(dst->data[1] + static_cast<ptrdiff_t>(y) * dst->linesize[1], chroma + static_cast<size_t>(y) * map.RowPitch, row);
                }
            }
        }
        if (SUCCEEDED(hr)) {
            context->Unmap(state.staging, 0);
        }
    }

    context->Release();
    device->Release();
    return err;
}

void prepareD3D11Setup(D3D11State& state, int video_format) {
    state.hwPixelFormat = AV_PIX_FMT_D3D11;
    state.hwSurfaceFormat = (video_format & VIDEO_FORMAT_MASK_10BIT) ? AV_PIX_FMT_P010 : AV_PIX_FMT_NV12;
}

int initializeD3D11HardwareDevice(D3D11State& state, AVBufferRef*& hw_device_ctx) {
    state.deviceSharedWithRenderer = false;
    state.unavailableReason = nullptr;

    auto* videoContext = static_cast<brls::SDLVideoContext*>(brls::Application::getPlatform()->getVideoContext());
    if (videoContext == nullptr) {
        brls::Logger::error("FFmpeg: SDL video context is unavailable for D3D11 decoding");
        return AVERROR(EINVAL);
    }

    auto* d3d11Context = videoContext->getD3D11Context();
    if (d3d11Context == nullptr) {
        brls::Logger::error("FFmpeg: Borealis D3D11 context is unavailable for hardware decoding");
        return AVERROR(EINVAL);
    }

    ID3D11Device* device = d3d11Context->getDevice();
    ID3D11DeviceContext* deviceContext = d3d11Context->getDeviceContext();
    if (device == nullptr || deviceContext == nullptr) {
        brls::Logger::error("FFmpeg: Failed to acquire shared D3D11 device for decoding");
        return AVERROR(EINVAL);
    }

    hw_device_ctx = av_hwdevice_ctx_alloc(AV_HWDEVICE_TYPE_D3D11VA);
    if (hw_device_ctx == nullptr) {
        brls::Logger::error("FFmpeg: Couldn't allocate D3D11 hardware device context");
        return AVERROR(ENOMEM);
    }

    auto* deviceContextRef = reinterpret_cast<AVHWDeviceContext*>(hw_device_ctx->data);
    auto* d3d11DeviceContext = reinterpret_cast<AVD3D11VADeviceContext*>(deviceContextRef->hwctx);

    // PRISMA!: the decoder thread copies frames through the same immediate
    // context the UI thread draws with. Without this D3D11 does not serialize
    // them, and a corrupted Map() makes FFmpeg abort the whole app.
    ID3D10Multithread* multithread = nullptr;
    if (SUCCEEDED(device->QueryInterface(__uuidof(ID3D10Multithread), reinterpret_cast<void**>(&multithread)))) {
        multithread->SetMultithreadProtected(TRUE);
        multithread->Release();
    } else {
        brls::Logger::warning("FFmpeg: D3D11 multithread protection is unavailable");
    }

    device->AddRef();
    deviceContext->AddRef();
    d3d11DeviceContext->device = device;
    d3d11DeviceContext->device_context = deviceContext;

    ID3D11VideoDevice* videoDevice = nullptr;
    const HRESULT videoHr = device->QueryInterface(IID_PPV_ARGS(&videoDevice));
    if (FAILED(videoHr) || videoDevice == nullptr) {
        av_buffer_unref(&hw_device_ctx);
        state.unavailableReason = "shared renderer device does not expose D3D11 video decode support";
        return AVERROR(ENOSYS);
    }

    const UINT decoderProfileCount = videoDevice->GetVideoDecoderProfileCount();
    videoDevice->Release();

    if (decoderProfileCount == 0) {
        av_buffer_unref(&hw_device_ctx);
        state.unavailableReason = "shared renderer device reports no video decoder profiles";
        return AVERROR(ENOSYS);
    }

    const int err = av_hwdevice_ctx_init(hw_device_ctx);
    if (err < 0) {
        av_buffer_unref(&hw_device_ctx);
    } else {
        state.deviceSharedWithRenderer = true;
    }

    return err;
}

int configureD3D11FramesContext(D3D11State& state, AVCodecContext* avctx, enum AVPixelFormat hwPixelFormat) {
    if (avctx->hw_device_ctx == nullptr) {
        return AVERROR(EINVAL);
    }

    AVBufferRef* framesRef = nullptr;
    int err = avcodec_get_hw_frames_parameters(avctx, avctx->hw_device_ctx, hwPixelFormat, &framesRef);
    if (err < 0) {
        return err;
    }

    auto* framesContext = reinterpret_cast<AVHWFramesContext*>(framesRef->data);
    auto* d3d11FramesContext = reinterpret_cast<AVD3D11VAFramesContext*>(framesContext->hwctx);

    framesContext->sw_format = state.hwSurfaceFormat;
    framesContext->initial_pool_size = std::max(
        framesContext->initial_pool_size,
        static_cast<int>(AVFrameQueue::capacityFor(
            Settings::instance().frames_queue_size())) +
            avctx->thread_count + 2);
    d3d11FramesContext->BindFlags |= D3D11_BIND_SHADER_RESOURCE;

    err = av_hwframe_ctx_init(framesRef);
    if (err >= 0) {
        av_buffer_unref(&avctx->hw_frames_ctx);
        avctx->hw_frames_ctx = av_buffer_ref(framesRef);
        if (avctx->hw_frames_ctx == nullptr) {
            err = AVERROR(ENOMEM);
        }
    }

    av_buffer_unref(&framesRef);
    return err;
}

void configureD3D11DecoderContext(D3D11State& state, AVCodecContext* decoderContext) {
    decoderContext->opaque = &state;
    decoderContext->get_format = &selectD3D11HardwareFormat;
    decoderContext->extra_hw_frames = static_cast<int>(AVFrameQueue::capacityFor(
        Settings::instance().frames_queue_size()));
}

void logD3D11HardwareInitFailure(const D3D11State& state, const char* error) {
    if (state.unavailableReason != nullptr) {
        brls::Logger::info("FFmpeg: Native D3D11 rendering is active, but {}. Using software video decode on this machine.", state.unavailableReason);
    } else {
        brls::Logger::warning("FFmpeg: Hardware D3D11 decode unavailable on the shared renderer device; continuing with software decode ({})", error);
    }
}

bool useD3D11ZeroCopyHolder(const D3D11State& state) {
    return state.zeroCopyActive;
}

} // namespace ffmpeg::decoder

#endif

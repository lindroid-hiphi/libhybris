#undef LOG_TAG
#define LOG_TAG "HwcComposer"

#include "LindroidComposerHal.h"
#include "HWC2.h"

#include <aidlcommonsupport/NativeHandle.h>
#include <android/binder_manager.h>
#include <android/binder_process.h>
#include <log/log.h>
#include <unistd.h>

namespace android {
namespace Hwc2 {

namespace {

using ::aidl::vendor::lindroid::composer::BnComposerCallback;
using LindroidDisplayConfiguration = ::aidl::vendor::lindroid::composer::DisplayConfiguration;
using LindroidIComposer = ::aidl::vendor::lindroid::composer::IComposer;
using AidlHardwareBuffer = ::aidl::android::hardware::graphics::common::HardwareBuffer;

class LindroidCallbackImpl : public BnComposerCallback {
public:
    explicit LindroidCallbackImpl(HWC2::ComposerCallback& callback) : mCallback(callback) {}

    ndk::ScopedAStatus onVsyncReceived(int32_t /*sequenceId*/, int64_t display,
                                       int64_t timestamp) override {
        mCallback.onComposerHalVsync(static_cast<HWC2::hal::HWDisplayId>(display), timestamp,
                                     16666666);
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus onHotplugReceived(int32_t /*sequenceId*/, int64_t display, bool connected,
                                         bool /*primaryDisplay*/) override {
#if ANDROID_VERSION_MAJOR < 14
        mCallback.onComposerHalHotplug(
                static_cast<HWC2::hal::HWDisplayId>(display),
                connected ? HWC2::hal::Connection::CONNECTED
                          : HWC2::hal::Connection::DISCONNECTED);
#else
        mCallback.onComposerHalHotplugEvent(
                static_cast<HWC2::hal::HWDisplayId>(display),
                connected ? HWC2::DisplayHotplugEvent::CONNECTED
                          : HWC2::DisplayHotplugEvent::DISCONNECTED);
#endif
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus onRefreshReceived(int32_t /*sequenceId*/, int64_t display) override {
        mCallback.onComposerHalRefresh(static_cast<HWC2::hal::HWDisplayId>(display));
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus onAppForegroundChanged(int32_t /*sequenceId*/, int64_t /*display*/,
                                              bool /*foreground*/) override {
        return ndk::ScopedAStatus::ok();
    }

private:
    HWC2::ComposerCallback& mCallback;
};

} // namespace

LindroidComposer::LindroidComposer() {
    ABinderProcess_startThreadPool();
    ndk::SpAIBinder binder(AServiceManager_waitForService("vendor.lindroid.composer"));
    mComposer = LindroidIComposer::fromBinder(binder);
    LOG_ALWAYS_FATAL_IF(!mComposer, "failed to connect to vendor.lindroid.composer");
    ALOGI("Connected to vendor.lindroid.composer");
}

LindroidComposer::~LindroidComposer() = default;

bool LindroidComposer::isSupported(OptionalFeature) const {
    return false;
}

std::vector<Capability> LindroidComposer::getCapabilities() {
    return {};
}

std::string LindroidComposer::dumpDebugInfo() {
    return "LindroidComposer\n";
}

void LindroidComposer::registerCallback(HWC2::ComposerCallback& callback) {
    mCallback = ndk::SharedRefBase::make<LindroidCallbackImpl>(callback);
    mComposer->registerCallback(mCallback, 0);
    mComposer->requestDisplay(0);
}

Error LindroidComposer::executeCommands(Display) {
    return Error::NONE;
}

uint32_t LindroidComposer::getMaxVirtualDisplayCount() {
    return 0;
}

Error LindroidComposer::createVirtualDisplay(uint32_t, uint32_t, PixelFormat*, Display*) {
    return Error::UNSUPPORTED;
}

Error LindroidComposer::destroyVirtualDisplay(Display) {
    return Error::UNSUPPORTED;
}

Error LindroidComposer::acceptDisplayChanges(Display display) {
    auto status = mComposer->acceptChanges(static_cast<int64_t>(display));
    return status.isOk() ? Error::NONE : Error::BAD_DISPLAY;
}

Error LindroidComposer::createLayer(Display display, Layer* outLayer) {
    std::lock_guard<std::mutex> lock(mMutex);
    Layer id = mNextLayerId++;
    mActiveLayer[display] = id;
    *outLayer = id;
    return Error::NONE;
}

Error LindroidComposer::destroyLayer(Display display, Layer layer) {
    std::lock_guard<std::mutex> lock(mMutex);
    auto it = mActiveLayer.find(display);
    if (it != mActiveLayer.end() && it->second == layer) {
        mActiveLayer.erase(it);
    }
    return Error::NONE;
}

Error LindroidComposer::getActiveConfig(Display display, Config* outConfig) {
    LindroidDisplayConfiguration cfg;
    auto status = mComposer->getActiveConfig(static_cast<int64_t>(display), &cfg);
    if (!status.isOk()) {
        return Error::BAD_DISPLAY;
    }
    {
        std::lock_guard<std::mutex> lock(mMutex);
        mConfigs[display] = cfg;
    }
    *outConfig = static_cast<Config>(cfg.configId);
    return Error::NONE;
}

Error LindroidComposer::getChangedCompositionTypes(Display, std::vector<Layer>* outLayers,
                                                   std::vector<Composition>* outTypes) {
    outLayers->clear();
    outTypes->clear();
    return Error::NONE;
}

Error LindroidComposer::getColorModes(Display, std::vector<ColorMode>* outModes) {
    *outModes = {ColorMode::NATIVE};
    return Error::NONE;
}

Error LindroidComposer::getDisplayAttribute(Display display, Config /*config*/,
                                            IComposerClient::Attribute attribute,
                                            int32_t* outValue) {
    LindroidDisplayConfiguration cfg;
    {
        std::lock_guard<std::mutex> lock(mMutex);
        auto it = mConfigs.find(display);
        if (it != mConfigs.end()) {
            cfg = it->second;
        } else {
            if (!mComposer->getActiveConfig(static_cast<int64_t>(display), &cfg).isOk()) {
                return Error::BAD_DISPLAY;
            }
            mConfigs[display] = cfg;
        }
    }

    switch (attribute) {
        case IComposerClient::Attribute::WIDTH:
            *outValue = cfg.width;
            return Error::NONE;
        case IComposerClient::Attribute::HEIGHT:
            *outValue = cfg.height;
            return Error::NONE;
        case IComposerClient::Attribute::VSYNC_PERIOD:
            *outValue = cfg.vsyncPeriod > 0 ? cfg.vsyncPeriod : 16666666;
            return Error::NONE;
        case IComposerClient::Attribute::DPI_X:
            *outValue = cfg.dpi.x > 0.0f ? static_cast<int32_t>(cfg.dpi.x * 1000.0f) : 400000;
            return Error::NONE;
        case IComposerClient::Attribute::DPI_Y:
            *outValue = cfg.dpi.y > 0.0f ? static_cast<int32_t>(cfg.dpi.y * 1000.0f) : 400000;
            return Error::NONE;
        default:
            return Error::BAD_PARAMETER;
    }
}

Error LindroidComposer::getDisplayConfigs(Display display, std::vector<Config>* outConfigs) {
    Config active = 0;
    Error err = getActiveConfig(display, &active);
    if (err != Error::NONE) {
        return err;
    }
    *outConfigs = {active};
    return Error::NONE;
}

Error LindroidComposer::getDisplayName(Display, std::string* outName) {
    *outName = "Lindroid Display";
    return Error::NONE;
}

Error LindroidComposer::getDisplayRequests(Display, uint32_t* outDisplayRequestMask,
                                           std::vector<Layer>* outLayers,
                                           std::vector<uint32_t>* outLayerRequestMasks) {
    *outDisplayRequestMask = 0;
    outLayers->clear();
    outLayerRequestMasks->clear();
    return Error::NONE;
}

Error LindroidComposer::getDozeSupport(Display, bool* outSupport) {
    *outSupport = false;
    return Error::NONE;
}

Error LindroidComposer::hasDisplayIdleTimerCapability(Display, bool* outSupport) {
    *outSupport = false;
    return Error::NONE;
}

Error LindroidComposer::getHdrCapabilities(Display, std::vector<Hdr>* outHdrTypes,
                                           float* outMaxLuminance, float* outMaxAverageLuminance,
                                           float* outMinLuminance) {
    outHdrTypes->clear();
    *outMaxLuminance = 500.0f;
    *outMaxAverageLuminance = 500.0f;
    *outMinLuminance = 0.0f;
    return Error::NONE;
}

Error LindroidComposer::getReleaseFences(Display display, std::vector<Layer>* outLayers,
                                         std::vector<int>* outReleaseFences) {
    outLayers->clear();
    outReleaseFences->clear();

    ndk::ScopedFileDescriptor fence;
    auto status = mComposer->getReleaseFence(static_cast<int64_t>(display), &fence);
    if (!status.isOk()) {
        return Error::BAD_DISPLAY;
    }

    Layer layerId = 0;
    {
        std::lock_guard<std::mutex> lock(mMutex);
        auto it = mActiveLayer.find(display);
        if (it != mActiveLayer.end()) {
            layerId = it->second;
        }
    }

    if (layerId != 0) {
        outLayers->push_back(layerId);
        int fd = (fence.get() >= 0) ? dup(fence.get()) : -1;
        outReleaseFences->push_back(fd);
    }
    return Error::NONE;
}

Error LindroidComposer::presentDisplay(Display display, int* outPresentFence) {
    ndk::ScopedFileDescriptor fence;
    auto status = mComposer->present(static_cast<int64_t>(display), &fence);
    if (!status.isOk()) {
        return Error::BAD_DISPLAY;
    }
    *outPresentFence = (fence.get() >= 0) ? dup(fence.get()) : -1;
    return Error::NONE;
}

Error LindroidComposer::setActiveConfig(Display, Config) {
    return Error::NONE;
}

Error LindroidComposer::setClientTarget(Display display, uint32_t slot,
                                        const sp<GraphicBuffer>& target, int acquireFence,
                                        Dataspace, const std::vector<IComposerClient::Rect>&,
                                        float) {
    sp<GraphicBuffer> buf = target;
    {
        std::lock_guard<std::mutex> lock(mMutex);
        if (buf != nullptr) {
            mClientTargetSlots[display][slot] = buf;
        } else {
            auto dispIt = mClientTargetSlots.find(display);
            if (dispIt != mClientTargetSlots.end()) {
                auto slotIt = dispIt->second.find(slot);
                if (slotIt != dispIt->second.end()) {
                    buf = slotIt->second;
                }
            }
        }
    }

    if (buf != nullptr) {
        return setLayerBuffer(display, 0, slot, buf, acquireFence);
    }
    if (acquireFence >= 0) {
        close(acquireFence);
    }
    return Error::NONE;
}

#if ANDROID_VERSION_MAJOR < 9
Error LindroidComposer::setColorMode(Display, ColorMode) {
    return Error::NONE;
}
#else
Error LindroidComposer::setColorMode(Display, ColorMode, RenderIntent) {
    return Error::NONE;
}
#endif

Error LindroidComposer::setColorTransform(Display, const float*) {
    return Error::NONE;
}

Error LindroidComposer::setOutputBuffer(Display, const native_handle_t*, int releaseFence) {
    if (releaseFence >= 0) {
        close(releaseFence);
    }
    return Error::UNSUPPORTED;
}

Error LindroidComposer::setPowerMode(Display display, IComposerClient::PowerMode mode) {
    auto status =
            mComposer->setPowerMode(static_cast<int64_t>(display), static_cast<int32_t>(mode));
    return status.isOk() ? Error::NONE : Error::BAD_DISPLAY;
}

Error LindroidComposer::setVsyncEnabled(Display display, IComposerClient::Vsync enabled) {
    auto status = mComposer->setVsyncEnabled(static_cast<int64_t>(display),
                                           static_cast<int32_t>(enabled));
    return status.isOk() ? Error::NONE : Error::BAD_DISPLAY;
}

Error LindroidComposer::setClientTargetSlotCount(Display) {
    return Error::NONE;
}

Error LindroidComposer::validateDisplay(Display, nsecs_t, int32_t, uint32_t* outNumTypes,
                                        uint32_t* outNumRequests) {
    *outNumTypes = 0;
    *outNumRequests = 0;
    return Error::NONE;
}

Error LindroidComposer::presentOrValidateDisplay(Display display, nsecs_t, int32_t,
                                                 uint32_t* outNumTypes, uint32_t* outNumRequests,
                                                 int* outPresentFence, uint32_t* state) {
    *outNumTypes = 0;
    *outNumRequests = 0;
    *state = 1;
    return presentDisplay(display, outPresentFence);
}

Error LindroidComposer::setCursorPosition(Display, Layer, int32_t, int32_t) {
    return Error::NONE;
}

Error LindroidComposer::setLayerBuffer(Display display, Layer, uint32_t,
                                       const sp<GraphicBuffer>& buffer, int acquireFence) {
    if (buffer == nullptr) {
        if (acquireFence >= 0) {
            close(acquireFence);
        }
        return Error::BAD_PARAMETER;
    }

    AidlHardwareBuffer hwBuf;
    hwBuf.description.width = static_cast<int32_t>(buffer->getWidth());
    hwBuf.description.height = static_cast<int32_t>(buffer->getHeight());
    hwBuf.description.layers = static_cast<int32_t>(buffer->getLayerCount());
    hwBuf.description.format =
            static_cast<::aidl::android::hardware::graphics::common::PixelFormat>(
                    buffer->getPixelFormat());
    hwBuf.description.usage =
            static_cast<::aidl::android::hardware::graphics::common::BufferUsage>(
                    buffer->getUsage());
    hwBuf.description.stride = static_cast<int32_t>(buffer->getStride());
    hwBuf.handle = dupToAidl(buffer->getNativeBuffer()->handle);

    ndk::ScopedFileDescriptor fenceFd(acquireFence >= 0 ? acquireFence : -1);

    int32_t ret = 0;
    auto status = mComposer->setBuffer(static_cast<int64_t>(display), hwBuf, fenceFd, &ret);
    if (!status.isOk() || ret != 0) {
        ALOGE("setBuffer failed: ok=%d msg=%s ret=%d", status.isOk(), status.getMessage(), ret);
        return Error::BAD_PARAMETER;
    }
    return Error::NONE;
}

Error LindroidComposer::setLayerSurfaceDamage(Display, Layer,
                                              const std::vector<IComposerClient::Rect>&) {
    return Error::NONE;
}

Error LindroidComposer::setLayerBlendMode(Display, Layer, IComposerClient::BlendMode) {
    return Error::NONE;
}

Error LindroidComposer::setLayerColor(Display, Layer, const Color&) {
    return Error::NONE;
}

Error LindroidComposer::setLayerCompositionType(Display, Layer, Composition) {
    return Error::NONE;
}

Error LindroidComposer::setLayerDataspace(Display, Layer, Dataspace) {
    return Error::NONE;
}

Error LindroidComposer::setLayerDisplayFrame(Display, Layer, const IComposerClient::Rect&) {
    return Error::NONE;
}

Error LindroidComposer::setLayerPlaneAlpha(Display, Layer, float) {
    return Error::NONE;
}

Error LindroidComposer::setLayerSidebandStream(Display, Layer, const native_handle_t*) {
    return Error::NONE;
}

Error LindroidComposer::setLayerSourceCrop(Display, Layer, const IComposerClient::FRect&) {
    return Error::NONE;
}

Error LindroidComposer::setLayerTransform(Display, Layer, Transform) {
    return Error::NONE;
}

Error LindroidComposer::setLayerVisibleRegion(Display, Layer,
                                              const std::vector<IComposerClient::Rect>&) {
    return Error::NONE;
}

Error LindroidComposer::setLayerZOrder(Display, Layer, uint32_t) {
    return Error::NONE;
}

#if ANDROID_VERSION_MAJOR >= 9
Error LindroidComposer::setLayerPerFrameMetadata(
        Display, Layer, const std::vector<IComposerClient::PerFrameMetadata>&) {
    return Error::NONE;
}

std::vector<IComposerClient::PerFrameMetadataKey> LindroidComposer::getPerFrameMetadataKeys(
        Display) {
    return {};
}

Error LindroidComposer::getRenderIntents(Display, ColorMode,
                                         std::vector<RenderIntent>* outRenderIntents) {
    *outRenderIntents = {RenderIntent::COLORIMETRIC};
    return Error::NONE;
}

Error LindroidComposer::getDataspaceSaturationMatrix(Dataspace, mat4* outMatrix) {
    *outMatrix = mat4();
    return Error::NONE;
}
#endif

#if ANDROID_VERSION_MAJOR >= 10
Error LindroidComposer::getDisplayIdentificationData(Display, uint8_t*, std::vector<uint8_t>*) {
    return Error::UNSUPPORTED;
}

Error LindroidComposer::setLayerColorTransform(Display, Layer, const float*) {
    return Error::NONE;
}

Error LindroidComposer::getDisplayedContentSamplingAttributes(Display, PixelFormat*, Dataspace*,
                                                              uint8_t*) {
    return Error::UNSUPPORTED;
}

Error LindroidComposer::setDisplayContentSamplingEnabled(Display, bool, uint8_t, uint64_t) {
    return Error::UNSUPPORTED;
}

Error LindroidComposer::getDisplayedContentSample(Display, uint64_t, uint64_t,
                                                  DisplayedFrameStats*) {
    return Error::UNSUPPORTED;
}

Error LindroidComposer::getDisplayCapabilities(Display, std::vector<DisplayCapability>* outCaps) {
    outCaps->clear();
    return Error::NONE;
}

Error LindroidComposer::setLayerPerFrameMetadataBlobs(Display, Layer,
                                                      const std::vector<PerFrameMetadataBlob>&) {
    return Error::NONE;
}

Error LindroidComposer::setDisplayBrightness(Display, float, float,
                                             const DisplayBrightnessOptions&) {
    return Error::NONE;
}
#endif

#if ANDROID_VERSION_MAJOR >= 11
V2_4::Error LindroidComposer::getDisplayConnectionType(
        Display, IComposerClient::DisplayConnectionType* outType) {
    *outType = IComposerClient::DisplayConnectionType::INTERNAL;
    return V2_4::Error::NONE;
}

V2_4::Error LindroidComposer::getDisplayVsyncPeriod(Display display,
                                                    VsyncPeriodNanos* outVsyncPeriod) {
    int32_t period = 16666666;
    getDisplayAttribute(display, 0, IComposerClient::Attribute::VSYNC_PERIOD, &period);
    *outVsyncPeriod = static_cast<VsyncPeriodNanos>(period);
    return V2_4::Error::NONE;
}

V2_4::Error LindroidComposer::setActiveConfigWithConstraints(
        Display, Config, const IComposerClient::VsyncPeriodChangeConstraints&,
        VsyncPeriodChangeTimeline* outTimeline) {
    outTimeline->newVsyncAppliedTimeNanos = 0;
    outTimeline->refreshRequired = false;
    outTimeline->refreshTimeNanos = 0;
    return V2_4::Error::NONE;
}

V2_4::Error LindroidComposer::setAutoLowLatencyMode(Display, bool) {
    return V2_4::Error::UNSUPPORTED;
}

V2_4::Error LindroidComposer::getSupportedContentTypes(
        Display, std::vector<IComposerClient::ContentType>* outTypes) {
    outTypes->clear();
    return V2_4::Error::NONE;
}

V2_4::Error LindroidComposer::setContentType(Display, IComposerClient::ContentType) {
    return V2_4::Error::NONE;
}

V2_4::Error LindroidComposer::setLayerGenericMetadata(Display, Layer, const std::string&, bool,
                                                      const std::vector<uint8_t>&) {
    return V2_4::Error::NONE;
}

V2_4::Error LindroidComposer::getLayerGenericMetadataKeys(
        std::vector<IComposerClient::LayerGenericMetadataKey>*) {
    return V2_4::Error::NONE;
}

Error LindroidComposer::getClientTargetProperty(Display, ClientTargetProperty*) {
    return Error::UNSUPPORTED;
}
#endif

#if ANDROID_VERSION_MAJOR >= 13
Error LindroidComposer::setLayerBrightness(Display, Layer, float) {
    return Error::NONE;
}

Error LindroidComposer::setLayerBlockingRegion(Display, Layer,
                                               const std::vector<IComposerClient::Rect>&) {
    return Error::NONE;
}

Error LindroidComposer::setBootDisplayConfig(Display, Config) {
    return Error::UNSUPPORTED;
}

Error LindroidComposer::clearBootDisplayConfig(Display) {
    return Error::UNSUPPORTED;
}

Error LindroidComposer::getPreferredBootDisplayConfig(Display, Config*) {
    return Error::UNSUPPORTED;
}

Error LindroidComposer::getDisplayDecorationSupport(
        Display,
        std::optional<::aidl::android::hardware::graphics::common::DisplayDecorationSupport>*
                support) {
    *support = std::nullopt;
    return Error::NONE;
}

Error LindroidComposer::setIdleTimerEnabled(Display, std::chrono::milliseconds) {
    return Error::UNSUPPORTED;
}

Error LindroidComposer::getPhysicalDisplayOrientation(Display,
                                                      AidlTransform* outDisplayOrientation) {
    *outDisplayOrientation = AidlTransform::NONE;
    return Error::NONE;
}
#endif

#if ANDROID_VERSION_MAJOR >= 14
Error LindroidComposer::getOverlaySupport(V3_0::OverlayProperties*) {
    return Error::UNSUPPORTED;
}

Error LindroidComposer::getHdrConversionCapabilities(
        std::vector<::aidl::android::hardware::graphics::common::HdrConversionCapability>* out) {
    out->clear();
    return Error::NONE;
}

Error LindroidComposer::setHdrConversionStrategy(
        ::aidl::android::hardware::graphics::common::HdrConversionStrategy, Hdr*) {
    return Error::UNSUPPORTED;
}

Error LindroidComposer::setRefreshRateChangedCallbackDebugEnabled(Display, bool) {
    return Error::UNSUPPORTED;
}

Error LindroidComposer::notifyExpectedPresent(Display, nsecs_t, int32_t) {
    return Error::NONE;
}
#endif

void LindroidComposer::onHotplugConnect(Display display) {
    mComposer->onHotplug(static_cast<int64_t>(display), true);
}

void LindroidComposer::onHotplugDisconnect(Display display) {
    mComposer->onHotplug(static_cast<int64_t>(display), false);
}

} // namespace Hwc2
} // namespace android

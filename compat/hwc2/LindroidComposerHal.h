#pragma once

#include "ComposerHal.h"

#include <aidl/vendor/lindroid/composer/BnComposerCallback.h>
#include <aidl/vendor/lindroid/composer/IComposer.h>
#include <android/binder_auto_utils.h>
#include <mutex>
#include <unordered_map>

namespace android {
namespace Hwc2 {

class LindroidComposer final : public Composer {
public:
    LindroidComposer();
    ~LindroidComposer() override;

    bool isSupported(OptionalFeature) const override;
    std::vector<Capability> getCapabilities() override;
    std::string dumpDebugInfo() override;
    void registerCallback(HWC2::ComposerCallback& callback) override;
    Error executeCommands(Display) override;
    uint32_t getMaxVirtualDisplayCount() override;
    Error createVirtualDisplay(uint32_t width, uint32_t height, PixelFormat*,
                               Display* outDisplay) override;
    Error destroyVirtualDisplay(Display display) override;
    Error acceptDisplayChanges(Display display) override;
    Error createLayer(Display display, Layer* outLayer) override;
    Error destroyLayer(Display display, Layer layer) override;
    Error getActiveConfig(Display display, Config* outConfig) override;
    Error getChangedCompositionTypes(Display display, std::vector<Layer>* outLayers,
                                     std::vector<Composition>* outTypes) override;
    Error getColorModes(Display display, std::vector<ColorMode>* outModes) override;
    Error getDisplayAttribute(Display display, Config config,
                              IComposerClient::Attribute attribute, int32_t* outValue) override;
    Error getDisplayConfigs(Display display, std::vector<Config>* outConfigs) override;
    Error getDisplayName(Display display, std::string* outName) override;
    Error getDisplayRequests(Display display, uint32_t* outDisplayRequestMask,
                             std::vector<Layer>* outLayers,
                             std::vector<uint32_t>* outLayerRequestMasks) override;
    Error getDozeSupport(Display display, bool* outSupport) override;
    Error hasDisplayIdleTimerCapability(Display display, bool* outSupport) override;
    Error getHdrCapabilities(Display display, std::vector<Hdr>* outHdrTypes,
                             float* outMaxLuminance, float* outMaxAverageLuminance,
                             float* outMinLuminance) override;
    Error getReleaseFences(Display display, std::vector<Layer>* outLayers,
                           std::vector<int>* outReleaseFences) override;
    Error presentDisplay(Display display, int* outPresentFence) override;
    Error setActiveConfig(Display display, Config config) override;
    Error setClientTarget(Display display, uint32_t slot, const sp<GraphicBuffer>& target,
                          int acquireFence, Dataspace dataspace,
                          const std::vector<IComposerClient::Rect>& damage,
                          float hdrSdrRatio) override;
#if ANDROID_VERSION_MAJOR < 9
    Error setColorMode(Display display, ColorMode mode) override;
#else
    Error setColorMode(Display display, ColorMode mode, RenderIntent renderIntent) override;
#endif
    Error setColorTransform(Display display, const float* matrix) override;
    Error setOutputBuffer(Display display, const native_handle_t* buffer,
                          int releaseFence) override;
    Error setPowerMode(Display display, IComposerClient::PowerMode mode) override;
    Error setVsyncEnabled(Display display, IComposerClient::Vsync enabled) override;
    Error setClientTargetSlotCount(Display display) override;
    Error validateDisplay(Display display, nsecs_t expectedPresentTime,
                          int32_t frameIntervalNs, uint32_t* outNumTypes,
                          uint32_t* outNumRequests) override;
    Error presentOrValidateDisplay(Display display, nsecs_t expectedPresentTime,
                                   int32_t frameIntervalNs, uint32_t* outNumTypes,
                                   uint32_t* outNumRequests, int* outPresentFence,
                                   uint32_t* state) override;
    Error setCursorPosition(Display display, Layer layer, int32_t x, int32_t y) override;
    Error setLayerBuffer(Display display, Layer layer, uint32_t slot,
                         const sp<GraphicBuffer>& buffer, int acquireFence) override;
    Error setLayerSurfaceDamage(Display display, Layer layer,
                                const std::vector<IComposerClient::Rect>& damage) override;
    Error setLayerBlendMode(Display display, Layer layer,
                            IComposerClient::BlendMode mode) override;
    Error setLayerColor(Display display, Layer layer, const Color& color) override;
    Error setLayerCompositionType(Display display, Layer layer, Composition type) override;
    Error setLayerDataspace(Display display, Layer layer, Dataspace dataspace) override;
    Error setLayerDisplayFrame(Display display, Layer layer,
                               const IComposerClient::Rect& frame) override;
    Error setLayerPlaneAlpha(Display display, Layer layer, float alpha) override;
    Error setLayerSidebandStream(Display display, Layer layer,
                                 const native_handle_t* stream) override;
    Error setLayerSourceCrop(Display display, Layer layer,
                             const IComposerClient::FRect& crop) override;
    Error setLayerTransform(Display display, Layer layer, Transform transform) override;
    Error setLayerVisibleRegion(Display display, Layer layer,
                                const std::vector<IComposerClient::Rect>& visible) override;
    Error setLayerZOrder(Display display, Layer layer, uint32_t z) override;

#if ANDROID_VERSION_MAJOR >= 9
    Error setLayerPerFrameMetadata(
            Display display, Layer layer,
            const std::vector<IComposerClient::PerFrameMetadata>& perFrameMetadatas) override;
    std::vector<IComposerClient::PerFrameMetadataKey> getPerFrameMetadataKeys(
            Display display) override;
    Error getRenderIntents(Display display, ColorMode colorMode,
                           std::vector<RenderIntent>* outRenderIntents) override;
    Error getDataspaceSaturationMatrix(Dataspace dataspace, mat4* outMatrix) override;
#endif

#if ANDROID_VERSION_MAJOR >= 10
    Error getDisplayIdentificationData(Display display, uint8_t* outPort,
                                       std::vector<uint8_t>* outData) override;
    Error setLayerColorTransform(Display display, Layer layer, const float* matrix) override;
    Error getDisplayedContentSamplingAttributes(Display display, PixelFormat* outFormat,
                                                Dataspace* outDataspace,
                                                uint8_t* outComponentMask) override;
    Error setDisplayContentSamplingEnabled(Display display, bool enabled,
                                           uint8_t componentMask, uint64_t maxFrames) override;
    Error getDisplayedContentSample(Display display, uint64_t maxFrames, uint64_t timestamp,
                                    DisplayedFrameStats* outStats) override;
    Error getDisplayCapabilities(Display display,
                                 std::vector<DisplayCapability>* outCapabilities) override;
    Error setLayerPerFrameMetadataBlobs(
            Display display, Layer layer,
            const std::vector<PerFrameMetadataBlob>& metadata) override;
    Error setDisplayBrightness(Display display, float brightness, float brightnessNits,
                               const DisplayBrightnessOptions& options) override;
#endif

#if ANDROID_VERSION_MAJOR >= 11
    V2_4::Error getDisplayConnectionType(
            Display display, IComposerClient::DisplayConnectionType* outType) override;
    V2_4::Error getDisplayVsyncPeriod(Display display,
                                      VsyncPeriodNanos* outVsyncPeriod) override;
    V2_4::Error setActiveConfigWithConstraints(
            Display display, Config config,
            const IComposerClient::VsyncPeriodChangeConstraints& vsyncPeriodChangeConstraints,
            VsyncPeriodChangeTimeline* outTimeline) override;
    V2_4::Error setAutoLowLatencyMode(Display displayId, bool on) override;
    V2_4::Error getSupportedContentTypes(
            Display displayId,
            std::vector<IComposerClient::ContentType>* outSupportedContentTypes) override;
    V2_4::Error setContentType(Display displayId,
                               IComposerClient::ContentType contentType) override;
    V2_4::Error setLayerGenericMetadata(Display display, Layer layer,
                                        const std::string& key, bool mandatory,
                                        const std::vector<uint8_t>& value) override;
    V2_4::Error getLayerGenericMetadataKeys(
            std::vector<IComposerClient::LayerGenericMetadataKey>* outKeys) override;
    Error getClientTargetProperty(Display display,
                                  ClientTargetProperty* outClientTargetProperty) override;
#endif

#if ANDROID_VERSION_MAJOR >= 13
    Error setLayerBrightness(Display display, Layer layer, float brightness) override;
    Error setLayerBlockingRegion(Display display, Layer layer,
                                 const std::vector<IComposerClient::Rect>& blocking) override;
    Error setBootDisplayConfig(Display displayId, Config) override;
    Error clearBootDisplayConfig(Display displayId) override;
    Error getPreferredBootDisplayConfig(Display displayId, Config*) override;
    Error getDisplayDecorationSupport(
            Display display,
            std::optional<::aidl::android::hardware::graphics::common::DisplayDecorationSupport>*
                    support) override;
    Error setIdleTimerEnabled(Display displayId, std::chrono::milliseconds timeout) override;
    Error getPhysicalDisplayOrientation(Display displayId, AidlTransform* outDisplayOrientation) override;
#endif
#if ANDROID_VERSION_MAJOR >= 14
Error getOverlaySupport(V3_0::OverlayProperties* outProperties) override;
    Error getHdrConversionCapabilities(
            std::vector<::aidl::android::hardware::graphics::common::HdrConversionCapability>*)
            override;
    Error setHdrConversionStrategy(
            ::aidl::android::hardware::graphics::common::HdrConversionStrategy, Hdr*) override;
Error setRefreshRateChangedCallbackDebugEnabled(Display, bool) override;
Error notifyExpectedPresent(Display, nsecs_t expectedPresentTime,
int32_t frameIntervalNs) override;
#endif
void onHotplugConnect(Display) override;
void onHotplugDisconnect(Display) override;
private:
std::unordered_map<Display, std::unordered_map<uint32_t, sp<GraphicBuffer>>> mClientTargetSlots;
std::shared_ptr<::aidl::vendor::lindroid::composer::IComposer> mComposer;
std::shared_ptr<::aidl::vendor::lindroid::composer::IComposerCallback> mCallback;
std::mutex mMutex;
Layer mNextLayerId = 1;
std::unordered_map<Display, Layer> mActiveLayer;
std::unordered_map<Display, ::aidl::vendor::lindroid::composer::DisplayConfiguration> mConfigs;
};
} // namespace Hwc2
} // namespace android

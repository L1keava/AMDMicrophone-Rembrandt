//
//  AMDMicrophoneEngine.cpp
//  AMDMicrophone
//
//  Created by Huy Duong on 30/06/2023.
//

#include "AMDMicrophoneEngine.hpp"

#include "AMDMicrophoneCommon.hpp"
#include "AMDMicrophoneDevice.hpp"

#include <IOKit/audio/IOAudioDefines.h>
#include <IOKit/audio/IOAudioDevice.h>
#include <IOKit/audio/IOAudioLevelControl.h>
#include <IOKit/audio/IOAudioToggleControl.h>

#define super IOAudioEngine

OSDefineMetaClassAndStructors(AMDMicrophoneEngine, IOAudioEngine);

bool AMDMicrophoneEngine::createControls()
{
    bool result = false;
    IOAudioControl* control;

    control = IOAudioLevelControl::createVolumeControl(
        volume,
        0,
        MAX_VOLUME,
        (-22 << 16) + (32768),
        0,
        kIOAudioControlChannelIDAll,
        kIOAudioControlChannelNameAll,
        0,
        kIOAudioControlUsageInput
    );
    if (!control)
        goto Done;

    control->setValueChangeHandler((IOAudioControl::IntValueChangeHandler)gainChangeHandler, this);
    addDefaultAudioControl(control);
    control->release();

    result = true;

Done:
    return result;
}

IOAudioStream* AMDMicrophoneEngine::createNewAudioStream(
    IOAudioStreamDirection direction, void* sampleBuffer, UInt32 sampleBufferSize
)
{
    IOAudioStream* audioStream;

    audioStream = new IOAudioStream;
    if (audioStream) {
        if (!audioStream->initWithAudioEngine(this, direction, 1))
            audioStream->release();
        else {
            IOAudioSampleRate rate;
            IOAudioStreamFormat format = {
                NUM_CHANNELS,
                kIOAudioStreamSampleFormatLinearPCM,
                kIOAudioStreamNumericRepresentationSignedInt,
                SAMPLE_DEPTH,
                SAMPLE_WIDTH,
                kIOAudioStreamAlignmentLowByte,
                kIOAudioStreamByteOrderLittleEndian,
                true,
                0
            };

            audioStream->setSampleBuffer(sampleBuffer, sampleBufferSize);
            rate.fraction = 0;
            rate.whole = SAMPLE_RATE;
            audioStream->addAvailableFormat(&format, &rate, &rate);
            audioStream->setFormat(&format);
        }
    }

    return audioStream;
}

IOReturn AMDMicrophoneEngine::gainChangeHandler(
    IOService* target, IOAudioControl* gainControl, SInt32 oldValue, SInt32 newValue
)
{
    AMDMicrophoneEngine* that = (AMDMicrophoneEngine*)target;

    if (!that)
        return kIOReturnBadArgument;

    that->volume = newValue;

    return kIOReturnSuccess;
}

bool AMDMicrophoneEngine::init(AMDMicrophoneDevice* device)
{
    if (!super::init(NULL))
        return false;

    audioDevice = device;

    return true;
}

void AMDMicrophoneEngine::free()
{
    super::free();
}

bool AMDMicrophoneEngine::initHardware(IOService* provider)
{
    bool result = false;
    IOAudioSampleRate initialSampleRate;
    IOAudioStream* audioStream;

    if (!super::initHardware(provider))
        goto Done;

    setDescription(AMDMIC_DEVICE_NAME);
    setProperty("AMDMicrophoneContinuityVersion", "1.0.0");
    setProperty("AMDMicrophoneProfile", AMDMIC_PROFILE_NAME);
    setProperty("AMDMicrophoneSourceMode", (UInt32)AMDMIC_SOURCE_MODE, 32);
    setProperty("AMDMicrophoneSampleRate", (UInt32)AMDMIC_SAMPLE_RATE, 32);
    setProperty("AMDMicrophoneDefaultVolume", (UInt32)AMDMIC_DEFAULT_VOLUME, 32);
    setProperty("AMDMicrophoneMaximumSoftwareGainX100", (UInt32)(AMDMIC_INPUT_SOFTWARE_GAIN * 100.0f), 32);
    setProperty("ContinuityBaselineBeforeDMA", true);
    setProperty("ContinuityWrapCrossingTimestamp", true);

    initialSampleRate.whole = SAMPLE_RATE;
    initialSampleRate.fraction = 0;
    setSampleRate(&initialSampleRate);
    setNumSampleFramesPerBuffer(NUM_FRAMES);
    setInputSampleOffset(2 * PERIOD_FRAMES);

    if (!createControls())
        goto Done;

    audioStream = createNewAudioStream(
        kIOAudioStreamDirectionInput, audioDevice->dmaDescriptor->getBytesNoCopy(), BUFFER_SIZE
    );
    if (!audioStream)
        goto Done;
    addAudioStream(audioStream);
    audioStream->release();

    result = true;

Done:
    return result;
}

void AMDMicrophoneEngine::stop(IOService* provider)
{
    super::stop(provider);
}

IOReturn AMDMicrophoneEngine::convertInputSamples(
    const void* sampleBuf, void* destBuf, UInt32 firstSampleFrame, UInt32 numSampleFrames,
    const IOAudioStreamFormat* streamFormat, IOAudioStream* audioStream
)
{
    float* floatDestBuf;
    SInt32* inputBuf32;
    UInt32 firstSample = firstSampleFrame * streamFormat->fNumChannels;

    floatDestBuf = (float*)destBuf;
    inputBuf32 = &(((SInt32*)sampleBuf)[firstSample]);

    while (numSampleFrames-- > 0) {
        float sample;
#if AMDMIC_USE_UPSTREAM_EXPANDER
        float level;
        float targetGain;
#endif

        if (streamFormat->fNumChannels == 2) {
#if AMDMIC_SOURCE_MODE == AMDMIC_SOURCE_LEFT
            sample = (float)inputBuf32[0] / INT32_MAX;
#elif AMDMIC_SOURCE_MODE == AMDMIC_SOURCE_RIGHT
            sample = (float)inputBuf32[1] / INT32_MAX;
#else
            float left = (float)inputBuf32[0] / INT32_MAX;
            float right = (float)inputBuf32[1] / INT32_MAX;
            sample = (left + right) * 0.5f;
#endif
            inputBuf32 += 2;
        } else {
            sample = (float)*inputBuf32++ / INT32_MAX;
        }

#if AMDMIC_USE_UPSTREAM_EXPANDER
        // Generic compatibility profile: retain the upstream signal path.
        sample *= (float)volume / MAX_VOLUME;
        level = sample >= 0.0f ? sample : -sample;
        expanderEnvelope = expanderEnvelope * 0.990f + level * 0.010f;
        if (expanderEnvelope >= AMDMIC_INPUT_EXPANDER_THRESHOLD) {
            targetGain = 1.0f;
        } else {
            targetGain = AMDMIC_INPUT_EXPANDER_FLOOR
                + (1.0f - AMDMIC_INPUT_EXPANDER_FLOOR)
                    * expanderEnvelope / AMDMIC_INPUT_EXPANDER_THRESHOLD;
        }

        if (targetGain > expanderGain)
            expanderGain += (targetGain - expanderGain) * AMDMIC_INPUT_EXPANDER_ATTACK;
        else
            expanderGain += (targetGain - expanderGain) * AMDMIC_INPUT_EXPANDER_RELEASE;

        sample *= expanderGain;
        sample *= AMDMIC_INPUT_SOFTWARE_GAIN;
#else
        // Tested 5500U profile: remove DC/chassis rumble, then use a linear
        // volume control. Volume 50 is unity and 100 is 2x software gain.
        float highPassed = sample - highPassPreviousInput
            + AMDMIC_HIGHPASS_COEFFICIENT * highPassPreviousOutput;
        highPassPreviousInput = sample;
        highPassPreviousOutput = highPassed;
        sample = highPassed * ((float)volume / MAX_VOLUME) * AMDMIC_INPUT_SOFTWARE_GAIN;
#endif

        float magnitude = sample >= 0.0f ? sample : -sample;
        if (magnitude > 1.0f)
            inputOverloadFrameCount++;

#if AMDMIC_USE_UPSTREAM_EXPANDER
        if (sample > 1.0f)
            sample = 1.0f;
        else if (sample < -1.0f)
            sample = -1.0f;
#else
        if (magnitude > AMDMIC_SOFT_LIMITER_KNEE) {
            float excess = magnitude - AMDMIC_SOFT_LIMITER_KNEE;
            magnitude = AMDMIC_SOFT_LIMITER_KNEE
                + excess / (1.0f + AMDMIC_SOFT_LIMITER_STRENGTH * excess);
            sample = sample >= 0.0f ? magnitude : -magnitude;
        }
#endif

        if (startupFadeFrame < AMDMIC_STARTUP_FADE_FRAMES) {
            sample *= (float)startupFadeFrame / AMDMIC_STARTUP_FADE_FRAMES;
            startupFadeFrame++;
        }

        for (UInt32 channel = 0; channel < streamFormat->fNumChannels; channel++)
            *floatDestBuf++ = sample;

        convertedFrameCount++;
    }

    return kIOReturnSuccess;
}

UInt32 AMDMicrophoneEngine::getCurrentSampleFrame()
{
    return (UInt32)(audioDevice->getRelativeByteCount() % BUFFER_SIZE) / FRAME_SIZE;
}

IOReturn AMDMicrophoneEngine::performAudioEngineStart()
{
    takeTimeStamp(false);
    startupFadeFrame = 0;
    expanderEnvelope = 0.0f;
    expanderGain = AMDMIC_INPUT_EXPANDER_FLOOR;
    highPassPreviousInput = 0.0f;
    highPassPreviousOutput = 0.0f;
    convertedFrameCount = 0;
    inputOverloadFrameCount = 0;

    audioDevice->clearDMABuffer();
    audioDevice->initRingBuffer(ACP_MEM_WINDOW_START, BUFFER_SIZE, PERIOD_SIZE);
    audioDevice->writel(0x0, ACP_WOV_PDM_NO_OF_CHANNELS);
    audioDevice->writel(AMDMIC_PDM_DECIMATION_FACTOR, ACP_WOV_PDM_DECIMATION_FACTOR);

    IOReturn ret = audioDevice->startDMA();
    if (ret != kIOReturnSuccess)
        return ret;

    IODelay(100);
    setProperty("PDMClockControlReadback", audioDevice->readl(ACP_WOV_CLK_CTRL), 32);
    setProperty("PDMDecimationReadback", audioDevice->readl(ACP_WOV_PDM_DECIMATION_FACTOR), 32);
    setProperty(
        "PDMHardwareGainReadback",
        (audioDevice->readl(ACP_WOV_MISC_CTRL) & ACP_WOV_GAIN_CONTROL)
            >> ACP_WOV_GAIN_CONTROL_SHIFT,
        32
    );
    setProperty("DMAInitialAdvanceBytes", audioDevice->dmaInitialAdvanceBytes, 64);
    audioDevice->enableInterrupt();

    return kIOReturnSuccess;
}

IOReturn AMDMicrophoneEngine::performAudioEngineStop()
{
    audioDevice->disableInterrupt();
    IOReturn ret = audioDevice->stopDMA();

    setProperty("ConvertedFrameCount", convertedFrameCount, 64);
    setProperty("InputOverloadFrameCount", inputOverloadFrameCount, 64);
    setProperty("DMAInterruptCount", audioDevice->dmaInterruptCount, 64);
    setProperty("DMALoopTimestampCount", audioDevice->dmaTimestampCount, 64);
    setProperty("DMAMissedLoopCount", audioDevice->dmaMissedLoopCount, 64);
    setProperty("DMALastRelativeByteCount", audioDevice->dmaLastRelativeByteCount, 64);
    setProperty("DMAFinalLoopCount", audioDevice->lastLoopCount, 64);
    if (ret != kIOReturnSuccess)
        setProperty("LastDMAStopError", (UInt32)ret, 32);

    return ret;
}

IOReturn AMDMicrophoneEngine::performFormatChange(
    IOAudioStream* audioStream, const IOAudioStreamFormat* newFormat, const IOAudioSampleRate* newSampleRate
)
{
    IOReturn result = kIOReturnSuccess;

    if (newSampleRate) {
        switch (newSampleRate->whole) {
        case SAMPLE_RATE:
            result = kIOReturnSuccess;
            break;
        default:
            result = kIOReturnUnsupported;
            break;
        }
    }

    return result;
}

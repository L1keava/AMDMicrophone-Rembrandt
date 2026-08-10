//
//  AMDMicrophoneProfile.hpp
//  AMDMicrophone
//
//  Build-time hardware and signal-path profiles.
//

#ifndef AMDMicrophoneProfile_hpp
#define AMDMicrophoneProfile_hpp

#define AMDMIC_PROFILE_GENERIC 0
#define AMDMIC_PROFILE_RYZEN_5500U_RIGHT_GAIN2 1

#ifndef AMDMIC_PROFILE
#define AMDMIC_PROFILE AMDMIC_PROFILE_GENERIC
#endif

#define AMDMIC_SOURCE_AVERAGE 0
#define AMDMIC_SOURCE_LEFT    1
#define AMDMIC_SOURCE_RIGHT   2

#define AMDMIC_SAMPLE_RATE            48000
#define AMDMIC_PDM_CLOCK_CONTROL      7
#define AMDMIC_PDM_DECIMATION_FACTOR  2
#define AMDMIC_HARDWARE_GAIN          2

#if AMDMIC_PROFILE == AMDMIC_PROFILE_GENERIC

// Compatibility profile: keep the upstream signal path and change only DMA
// continuity/timestamp handling.
#define AMDMIC_PROFILE_NAME           "generic-continuity"
#define AMDMIC_DEVICE_NAME            "AMD Digital Microphone (Continuity Generic)"
#define AMDMIC_DEVICE_SHORT_NAME      "AMDMic Continuity Generic"
#define AMDMIC_SOURCE_MODE            AMDMIC_SOURCE_AVERAGE
#define AMDMIC_DEFAULT_VOLUME         100
#define AMDMIC_USE_UPSTREAM_EXPANDER  1
#define AMDMIC_INPUT_SOFTWARE_GAIN    3.0f
#define AMDMIC_STARTUP_FADE_FRAMES    (AMDMIC_SAMPLE_RATE / 2)

#elif AMDMIC_PROFILE == AMDMIC_PROFILE_RYZEN_5500U_RIGHT_GAIN2

// Tested profile: AMD Ryzen 5 5500U, Renoir-compatible ACP 1022:15e2 rev 0x01.
#define AMDMIC_PROFILE_NAME           "ryzen-5500u-right-gain2"
#define AMDMIC_DEVICE_NAME            "AMD Digital Microphone (Ryzen 5500U)"
#define AMDMIC_DEVICE_SHORT_NAME      "AMDMic Ryzen 5500U"
#define AMDMIC_SOURCE_MODE            AMDMIC_SOURCE_RIGHT
#define AMDMIC_DEFAULT_VOLUME         50
#define AMDMIC_USE_UPSTREAM_EXPANDER  0
#define AMDMIC_INPUT_SOFTWARE_GAIN    2.0f
#define AMDMIC_STARTUP_FADE_FRAMES    (AMDMIC_SAMPLE_RATE / 20)

#else
#error Unsupported AMDMIC_PROFILE
#endif

#define AMDMIC_INPUT_EXPANDER_THRESHOLD 0.018f
#define AMDMIC_INPUT_EXPANDER_FLOOR     0.18f
#define AMDMIC_INPUT_EXPANDER_ATTACK    0.05f
#define AMDMIC_INPUT_EXPANDER_RELEASE   0.001f

#define AMDMIC_HIGHPASS_COEFFICIENT 0.99f
#define AMDMIC_SOFT_LIMITER_KNEE    0.82f
#define AMDMIC_SOFT_LIMITER_STRENGTH (1.0f / (1.0f - AMDMIC_SOFT_LIMITER_KNEE))

#endif /* AMDMicrophoneProfile_hpp */

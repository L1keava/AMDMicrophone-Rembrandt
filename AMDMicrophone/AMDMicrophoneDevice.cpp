//
//  AMDMicrophoneDevice.cpp
//  AMDMicrophone
//
//  Created by Huy Duong on 25/06/2023.
//

#include "AMDMicrophoneDevice.hpp"

#include "AMDMicrophoneCommon.hpp"
#include "AMDMicrophoneEngine.hpp"

#include <IOKit/IOInterruptEventSource.h>
#include <IOKit/pci/IOPCIDevice.h>

#define super IOAudioDevice

OSDefineMetaClassAndStructors(AMDMicrophoneDevice, IOAudioDevice);

UInt32 AMDMicrophoneDevice::readl(UInt32 reg)
{
    return *(const volatile UInt32*)(baseAddr + reg - ACP_PHY_BASE_ADDRESS);
}

void AMDMicrophoneDevice::writel(UInt32 val, UInt32 reg)
{
    *(volatile UInt32*)(baseAddr + reg - ACP_PHY_BASE_ADDRESS) = val;
}

void AMDMicrophoneDevice::configDMA()
{
    UInt32 low, high, val;

    val = 0;

    UInt32 pteBase = isRembrandt ? ACP6X_SRAM_PTE_OFFSET : ACP_SRAM_PTE_OFFSET;
    UInt32 scratchBase = isRembrandt
        ? ACP6X_SCRATCH_REG_0 + ACP6X_PDM_PTE_OFFSET
        : ACP_SCRATCH_REG_0;

    writel(pteBase | BIT(31), ACP_AXI2AXI_ATU_BASE_ADDR_GRP_1);
    writel(ACP_PAGE_SIZE_4K_ENABLE, ACP_AXI2AXI_ATU_PAGE_SIZE_GRP_1);

    IOByteCount offset = 0;
    while (offset < dmaDescriptor->getLength()) {
        IOByteCount segmentLength = 0;
        addr64_t address = dmaDescriptor->getPhysicalSegment(offset, &segmentLength);

        if (!address || !segmentLength)
            break;

        low = (UInt32)address;
        high = (UInt32)(address >> 32);

        writel(low, scratchBase + val);
        high |= BIT(31);
        writel(high, scratchBase + val + 4);
        offset += ACP_DMA_PAGE_SIZE;
        val += 8;
    }
}

void AMDMicrophoneDevice::clearDMABuffer()
{
    UInt8* buffer = (UInt8*)dmaDescriptor->getBytesNoCopy();

    if (!buffer)
        return;

    for (UInt32 index = 0; index < BUFFER_SIZE; index++)
        buffer[index] = 0;
}

void AMDMicrophoneDevice::disableInterrupt()
{
    UInt32 statusRegister = isRembrandt ? ACP6X_EXTERNAL_INTR_STAT : ACP_EXTERNAL_INTR_STAT;
    UInt32 enableRegister = isRembrandt ? ACP6X_EXTERNAL_INTR_ENB : ACP_EXTERNAL_INTR_ENB;

    writel(ACP_EXT_INTR_STAT_CLEAR_MASK, statusRegister);
    writel(0x0, enableRegister);
}

void AMDMicrophoneDevice::enableClock()
{
    UInt32 val;

    writel(AMDMIC_PDM_CLOCK_CONTROL, ACP_WOV_CLK_CTRL);
    val = readl(ACP_WOV_MISC_CTRL);
    val &= ~ACP_WOV_GAIN_CONTROL;
    val |= (AMDMIC_HARDWARE_GAIN << ACP_WOV_GAIN_CONTROL_SHIFT) & ACP_WOV_GAIN_CONTROL;
    writel(val, ACP_WOV_MISC_CTRL);
}

void AMDMicrophoneDevice::enableInterrupt()
{
    UInt32 enableRegister = isRembrandt ? ACP6X_EXTERNAL_INTR_ENB : ACP_EXTERNAL_INTR_ENB;
    UInt32 controlRegister = isRembrandt ? ACP6X_EXTERNAL_INTR_CNTL : ACP_EXTERNAL_INTR_CNTL;

    writel(0x1, enableRegister);
    if (isRembrandt)
        writel(readl(controlRegister) | ACP_PDM_DMA_INTR_MASK, controlRegister);
    else
        writel(ACP_PDM_DMA_INTR_MASK, controlRegister);
}

UInt64 AMDMicrophoneDevice::getByteCount()
{
    UInt32 low, high;

    high = readl(ACP_WOV_RX_LINEARPOSITIONCNTR_HIGH);
    low = readl(ACP_WOV_RX_LINEARPOSITIONCNTR_LOW);

    return ((UInt64)high << 32) | low;
}

UInt64 AMDMicrophoneDevice::getRelativeByteCount()
{
    UInt64 byteCount = getByteCount();

    if (byteCount < dmaStartByteCount)
        return 0;

    return byteCount - dmaStartByteCount;
}

void AMDMicrophoneDevice::initRingBuffer(UInt32 physAddr, UInt32 bufferSize, UInt32 watermarkSize)
{
    if (isRembrandt)
        physAddr = ACP6X_MEM_WINDOW_START;

    writel(physAddr, ACP_WOV_RX_RINGBUFADDR);
    writel(bufferSize, ACP_WOV_RX_RINGBUFSIZE);
    writel(watermarkSize, ACP_WOV_RX_INTR_WATERMARK_SIZE);
    writel(0x1, ACP_AXI2AXI_ATU_CTRL);
}

IOReturn AMDMicrophoneDevice::powerOff()
{
    UInt32 val;
    UInt32 timeout;
    UInt32 controlRegister = isRembrandt ? ACP6X_PGFSM_CONTROL : ACP_PGFSM_CONTROL;
    UInt32 statusRegister = isRembrandt ? ACP6X_PGFSM_STATUS : ACP_PGFSM_STATUS;
    UInt32 statusMask = isRembrandt ? ACP6X_PGFSM_STATUS_MASK : ACP_PGFSM_STATUS_MASK;

    writel(ACP_PGFSM_CNTL_POWER_OFF_MASK, controlRegister);

    timeout = 0;
    while (++timeout < 500) {
        val = readl(statusRegister);
        if ((val & statusMask) == ACP_POWERED_OFF)
            return kIOReturnSuccess;
        IODelay(1);
    }

    return kIOReturnTimeout;
}

IOReturn AMDMicrophoneDevice::powerOn()
{
    UInt32 val;
    UInt32 timeout;
    UInt32 controlRegister = isRembrandt ? ACP6X_PGFSM_CONTROL : ACP_PGFSM_CONTROL;
    UInt32 statusRegister = isRembrandt ? ACP6X_PGFSM_STATUS : ACP_PGFSM_STATUS;
    UInt32 statusMask = isRembrandt ? ACP6X_PGFSM_STATUS_MASK : ACP_PGFSM_STATUS_MASK;
    UInt32 powerOnMask = isRembrandt ? ACP6X_PGFSM_CNTL_POWER_ON_MASK : ACP_PGFSM_CNTL_POWER_ON_MASK;

    val = readl(statusRegister);
    if (val == 0)
        return val;

    if ((val & statusMask) != ACP_POWER_ON_IN_PROGRESS)
        writel(powerOnMask, controlRegister);

    timeout = 0;
    while (++timeout < 500) {
        val = readl(statusRegister);
        if (!val)
            return kIOReturnSuccess;
        IODelay(1);
    }

    return kIOReturnTimeout;
}

IOReturn AMDMicrophoneDevice::reset()
{
    UInt32 val;
    UInt32 timeout;

    writel(0x1, ACP_SOFT_RESET);
    timeout = 0;
    while (++timeout < 500) {
        val = readl(ACP_SOFT_RESET);
        if (val & ACP_SOFT_RESET_SOFTRESET_AUDDONE_MASK)
            break;
        cpu_relax();
    }
    writel(0x0, ACP_SOFT_RESET);
    timeout = 0;
    while (++timeout < 500) {
        val = readl(ACP_SOFT_RESET);
        if (!val)
            return kIOReturnSuccess;
        cpu_relax();
    }
    return kIOReturnTimeout;
}

IOReturn AMDMicrophoneDevice::startDMA()
{
    UInt32 val;
    UInt32 timeout;

    writel(0x1, ACP_WOV_PDM_FIFO_FLUSH);
    enableClock();

    // The ACP linear position counter is monotonic and is not reset for each
    // stream. Capture the baseline before enabling DMA so relative byte zero
    // and ring-buffer byte zero refer to the same sample.
    dmaStartByteCount = getByteCount();
    lastLoopCount = 0;
    dmaInterruptCount = 0;
    dmaTimestampCount = 0;
    dmaMissedLoopCount = 0;
    dmaInitialAdvanceBytes = 0;
    dmaLastRelativeByteCount = 0;

    writel(0x1, ACP_WOV_PDM_ENABLE);
    writel(0x1, ACP_WOV_PDM_DMA_ENABLE);

    timeout = 0;
    while (++timeout < ACP_COUNTER) {
        val = readl(ACP_WOV_PDM_DMA_ENABLE);
        if ((val & 0x2) == ACP_PDM_DMA_EN_STATUS)
            break;
        IODelay(5);
    }

    if (timeout == ACP_COUNTER)
        return kIOReturnTimeout;

    dmaInitialAdvanceBytes = getRelativeByteCount();
    return kIOReturnSuccess;
}

IOReturn AMDMicrophoneDevice::stopDMA()
{
    UInt32 val;
    UInt32 timeout;

    val = readl(ACP_WOV_PDM_DMA_ENABLE);
    if (val & 0x1) {
        writel(0x0, ACP_WOV_PDM_DMA_ENABLE);
        timeout = 0;
        while (++timeout < ACP_COUNTER) {
            val = readl(ACP_WOV_PDM_DMA_ENABLE);
            if (val == 0x0)
                break;
            IODelay(5);
        }
        if (timeout == ACP_COUNTER)
            return kIOReturnTimeout;
    }

    val = readl(ACP_WOV_PDM_ENABLE);
    if (val == 0x1)
        writel(0x0, ACP_WOV_PDM_ENABLE);

    writel(0x1, ACP_WOV_PDM_FIFO_FLUSH);

    return kIOReturnSuccess;
}

bool AMDMicrophoneDevice::createAudioEngine()
{
    bool result = false;

    audioEngine = new AMDMicrophoneEngine;
    if (!audioEngine)
        goto Done;

    if (!audioEngine->init(this))
        goto Done;

    if (activateAudioEngine(audioEngine) != kIOReturnSuccess)
        goto Done;

    result = true;

Done:
    if (audioEngine != NULL) {
        audioEngine->release();
    }

    return result;
}

int AMDMicrophoneDevice::findMSIInterruptTypeIndex()
{
    IOReturn ret;
    int index, source = 0;
    for (index = 0;; index++) {
        int interruptType;
        ret = pciDevice->getInterruptType(index, &interruptType);
        if (ret != kIOReturnSuccess)
            break;
        if (interruptType & kIOInterruptTypePCIMessaged) {
            source = index;
            break;
        }
    }
    return source;
}

void AMDMicrophoneDevice::interruptHandler()
{
    UInt32 val;
    UInt64 byteCount;
    UInt32 statusRegister = isRembrandt ? ACP6X_EXTERNAL_INTR_STAT : ACP_EXTERNAL_INTR_STAT;

    val = readl(statusRegister);
    if (val & BIT(ACP_PDM_DMA_STAT)) {
        writel(BIT(ACP_PDM_DMA_STAT), statusRegister);
        dmaInterruptCount++;
        byteCount = getRelativeByteCount();
        dmaLastRelativeByteCount = byteCount;

        // Interrupt delivery is not required to land on the exact byte where
        // the ring wraps. Timestamp a loop-number crossing instead of testing
        // byteCount % BUFFER_SIZE == 0.
        UInt64 loopCount = byteCount / BUFFER_SIZE;
        if (loopCount > lastLoopCount) {
            if (loopCount > lastLoopCount + 1)
                dmaMissedLoopCount += loopCount - lastLoopCount - 1;
            lastLoopCount = loopCount;
            dmaTimestampCount++;
            audioEngine->takeTimeStamp();
        }
    }
}

void AMDMicrophoneDevice::interruptOccurred(OSObject* owner, IOInterruptEventSource* src, int intCount)
{
    AMDMicrophoneDevice* that = (AMDMicrophoneDevice*)owner;

    if (that)
        that->interruptHandler();
}

IOService* AMDMicrophoneDevice::probe(IOService* provider, SInt32* score)
{
    pciDevice = OSDynamicCast(IOPCIDevice, provider);

    UInt8 revisionId = pciDevice->configRead8(kIOPCIConfigRevisionID);

    if (revisionId == 0x01) {
        isRembrandt = false;
        LOG("AMD Digital Microphone for Renoir\n");
    } else if (revisionId == 0x60) {
        isRembrandt = true;
        LOG("AMD Digital Microphone for Rembrandt ACP6x\n");
    } else {
        LOG("Unsupported ACP revision 0x%02x\n", revisionId);
        return NULL;
    }

    return this;
}

bool AMDMicrophoneDevice::initHardware(IOService* provider)
{
    bool result = false;
    IOWorkLoop* workLoop;

    if (!super::initHardware(provider)) {
        goto Done;
    }

    setDeviceName(AMDMIC_DEVICE_NAME);
    setDeviceShortName(AMDMIC_DEVICE_SHORT_NAME);
    setManufacturerName("AMD");
    setDeviceTransportType(kIOAudioDeviceTransportTypePCI);
    setProperty("AMDMicrophoneContinuityVersion", "1.0.0");
    setProperty("AMDMicrophoneACPGeneration", isRembrandt ? "Rembrandt ACP6x" : "Renoir ACP3x");
    setProperty("AMDMicrophoneProfile", AMDMIC_PROFILE_NAME);
    setProperty("PDMClockControlRequested", (UInt32)AMDMIC_PDM_CLOCK_CONTROL, 32);
    setProperty("PDMDecimationRequested", (UInt32)AMDMIC_PDM_DECIMATION_FACTOR, 32);
    setProperty("PDMHardwareGainRequested", (UInt32)AMDMIC_HARDWARE_GAIN, 32);
    setProperty("ContinuityBaselineBeforeDMA", true);
    setProperty("ContinuityWrapCrossingTimestamp", true);

    pciDevice->setBusMasterEnable(true);
    pciDevice->setIOEnable(true);
    pciDevice->setMemoryEnable(true);

    baseAddrMap = pciDevice->mapDeviceMemoryWithRegister(kIOPCIConfigBaseAddress0);
    if (!baseAddrMap)
        goto Done;

    baseAddr = baseAddrMap->getVirtualAddress();
    IOLog("ACP BAR0 length: 0x%llx\n", (unsigned long long)baseAddrMap->getLength());
    if (!baseAddr)
        goto Done;

    dmaDescriptor = IOBufferMemoryDescriptor::inTaskWithOptions(kernel_task, kIODirectionIn, BUFFER_SIZE);
    if (!dmaDescriptor)
        goto Done;
    if (dmaDescriptor->prepare(kIODirectionIn) != kIOReturnSuccess)
        goto Done;
    dmaPrepared = true;
    clearDMABuffer();

    workLoop = getWorkLoop();
    if (!workLoop)
        goto Done;

    irqEventSource = IOInterruptEventSource::interruptEventSource(
        this,
        (IOInterruptEventAction)&AMDMicrophoneDevice::interruptOccurred,
        provider,
        findMSIInterruptTypeIndex()
    );
    if (workLoop->addEventSource(irqEventSource) != kIOReturnSuccess)
        goto Done;

    irqEventSource->enable();

    if (!createAudioEngine())
        goto Done;

    if (powerOn() != kIOReturnSuccess)
        goto Done;

    writel(0x1, ACP_CONTROL);
    if (reset() != kIOReturnSuccess)
        goto Done;

    writel(0x3, isRembrandt ? ACP6X_CLKMUX_SEL : ACP_CLKMUX_SEL);

    configDMA();

    result = true;

Done:
    if (!result)
        free();

    return result;
}

void AMDMicrophoneDevice::stop(IOService* provider)
{
    if (irqEventSource)
        irqEventSource->disable();
    reset();

    writel(0x0, isRembrandt ? ACP6X_CLKMUX_SEL : ACP_CLKMUX_SEL);
    writel(0x0, ACP_CONTROL);
}

void AMDMicrophoneDevice::free()
{
    if (baseAddrMap) {
        baseAddrMap->release();
        baseAddrMap = NULL;
    }

    if (dmaDescriptor) {
        if (dmaPrepared) {
            dmaDescriptor->complete(kIODirectionIn);
            dmaPrepared = false;
        }
        dmaDescriptor->release();
        dmaDescriptor = NULL;
    }

    super::free();
}

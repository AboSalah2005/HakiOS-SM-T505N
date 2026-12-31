/* IOWatchdog compatibility service for the gta4l Darwin bring-up. */
#include <pexpert/arm64/board_config.h>

#if defined(ARM64_BOARD_CONFIG_BCM2837)
#include <IOKit/IOService.h>
#include <IOKit/IOUserClient.h>
#include <IOKit/IOKitKeys.h>
#include <IOKit/IOLib.h>
#include <IOKit/IOMemoryDescriptor.h>

class IOWatchdog : public IOService {
    OSDeclareDefaultStructors(IOWatchdog);
public:
    bool start(IOService *provider) APPLE_KEXT_OVERRIDE;
    IOReturn setProperties(OSObject *properties) APPLE_KEXT_OVERRIDE;
};
OSDefineMetaClassAndStructors(IOWatchdog, IOService);

bool IOWatchdog::start(IOService *provider) {
    if (!IOService::start(provider)) return false;
    setProperty(kIOUserClientClassKey, "IOWatchdogUserClient");
    setProperty("IOPMUPrimary", 1ULL, 32);
    registerService();
    IOLog("gta4l: IOWatchdog registered\n");
    return true;
}

IOReturn IOWatchdog::setProperties(__unused OSObject *properties) {
    return kIOReturnSuccess;
}

class IOWatchdogUserClient : public IOUserClient {
    OSDeclareDefaultStructors(IOWatchdogUserClient);
public:
    IOReturn clientClose(void) APPLE_KEXT_OVERRIDE;
    IOReturn externalMethod(uint32_t selector, IOExternalMethodArguments *args,
        IOExternalMethodDispatch *dispatch, OSObject *target,
        void *reference) APPLE_KEXT_OVERRIDE;
};
OSDefineMetaClassAndStructors(IOWatchdogUserClient, IOUserClient);

IOReturn IOWatchdogUserClient::clientClose(void) {
    terminate();
    return kIOReturnSuccess;
}

IOReturn IOWatchdogUserClient::externalMethod(uint32_t selector,
    IOExternalMethodArguments *args, __unused IOExternalMethodDispatch *dispatch,
    __unused OSObject *target, __unused void *reference) {
    if (!args || selector > 9) return kIOReturnUnsupported;
    for (uint32_t i = 0; i < args->scalarOutputCount; ++i)
        args->scalarOutput[i] = 0;
    if (args->structureOutputDescriptor) {
        IOByteCount len = args->structureOutputDescriptor->getLength();
        static const uint64_t zero = 0;
        for (IOByteCount off = 0; off < len; off += sizeof(zero))
            args->structureOutputDescriptor->writeBytes(off, &zero,
                len - off < sizeof(zero) ? len - off : sizeof(zero));
    } else if (args->structureOutput && args->structureOutputSize) {
        bzero(args->structureOutput, args->structureOutputSize);
    }
    return kIOReturnSuccess;
}
#endif

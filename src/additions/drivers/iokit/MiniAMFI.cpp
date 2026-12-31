/*
 * A narrowly scoped AppleMobileFileIntegrity user-client stand-in for the
 * signed launchd job cache used by this bring-up image.
 *
 * This is not a general code-signing policy or a TrustCache implementation.
 * Selector 6 accepts only exact 20-byte CDHashes verified from the local
 * iOS 26.6.2 and iOS 27.2 (24B119) launchd.plist.sig files. Every other
 * hash and selector is denied.
 */

#include <IOKit/IOLib.h>
#include <IOKit/IOKitKeys.h>
#include <IOKit/IOService.h>
#include <IOKit/IOUserClient.h>
#include <IOKit/IOMemoryDescriptor.h>
#include <sys/systm.h>

#include "MiniDrivers.h"

enum {
	kAMFIIsCdhashInTrustCache = 6,
	kAMFICdhashLength = 20,
};

static const uint8_t kLaunchdCacheCDHashes[][kAMFICdhashLength] = {
	{ 0x67, 0xdf, 0x2b, 0x0f, 0xe6, 0x9f, 0xcd, 0x12, 0xee, 0xb4,
	  0xc9, 0x90, 0x58, 0xd6, 0x07, 0x7a, 0xca, 0x9f, 0x4a, 0x34 },
	{ 0x47, 0x28, 0x82, 0xd4, 0x4c, 0x36, 0x08, 0x14, 0x0e, 0x71,
	  0x83, 0x2f, 0x44, 0xc2, 0x62, 0x1f, 0xbc, 0x56, 0x41, 0x88 },
};

class AppleMobileFileIntegrity : public IOService
{
	OSDeclareDefaultStructors(AppleMobileFileIntegrity);

public:
	virtual bool start(IOService * provider) APPLE_KEXT_OVERRIDE;
};

OSDefineMetaClassAndStructors(AppleMobileFileIntegrity, IOService);

bool
AppleMobileFileIntegrity::start(IOService * provider)
{
	if (!IOService::start(provider)) {
		return false;
	}
	setProperty(kIOUserClientClassKey, "AppleMobileFileIntegrityUserClient");
	setName("AppleMobileFileIntegrity");
	registerService();
	printf("HakiOS MiniAMFI: published pinned launchd-cache query service\n");
	return true;
}

class AppleMobileFileIntegrityUserClient : public IOUserClient
{
	OSDeclareDefaultStructors(AppleMobileFileIntegrityUserClient);

public:
	virtual IOReturn externalMethod(uint32_t selector, IOExternalMethodArguments * args,
	    IOExternalMethodDispatch * dispatch, OSObject * target, void * reference) APPLE_KEXT_OVERRIDE;
};

OSDefineMetaClassAndStructors(AppleMobileFileIntegrityUserClient, IOUserClient);

IOReturn
AppleMobileFileIntegrityUserClient::externalMethod(uint32_t selector, IOExternalMethodArguments * args,
	__unused IOExternalMethodDispatch * dispatch, __unused OSObject * target, __unused void * reference)
{
	static uint32_t loggedQueries;
	uint8_t cdhash[kAMFICdhashLength];
	bool allowed;
	bool traceQuery = loggedQueries < 8;

	if (traceQuery) {
		loggedQueries++;
		if (args == NULL) {
			printf("HakiOS MiniAMFI: query selector=%u args=null\n", selector);
		} else {
			uint64_t descriptorLength = args->structureInputDescriptor == NULL ? 0 :
			    args->structureInputDescriptor->getLength();
			printf("HakiOS MiniAMFI: query selector=%u scalar=%u/%u structure=%llu input=%p descriptor=%p/%llu output=%p\n",
			    selector, args->scalarInputCount, args->scalarOutputCount,
			    (unsigned long long)args->structureInputSize, args->structureInput,
			    args->structureInputDescriptor, (unsigned long long)descriptorLength, args->scalarOutput);
		}
	}

	if (selector != kAMFIIsCdhashInTrustCache || args == NULL || args->scalarInputCount != 1 ||
	    args->structureInputSize != kAMFICdhashLength) {
		return kIOReturnBadArgument;
	}
	if (args->structureInput != NULL) {
		memcpy(cdhash, args->structureInput, sizeof(cdhash));
	} else if (args->structureInputDescriptor != NULL) {
		IOMemoryDescriptor * input = args->structureInputDescriptor;
		if (input->getLength() != sizeof(cdhash) || input->prepare() != kIOReturnSuccess) {
			return kIOReturnBadArgument;
		}
		uint64_t copied = input->readBytes(0, cdhash, sizeof(cdhash));
		input->complete();
		if (copied != sizeof(cdhash)) {
			return kIOReturnBadArgument;
		}
	} else {
		return kIOReturnBadArgument;
	}

	/* The scalar's meaning is undocumented here; the decision is pinned to the verified CDHash. */
	allowed = false;
	for (uint32_t index = 0; index < sizeof(kLaunchdCacheCDHashes) / sizeof(kLaunchdCacheCDHashes[0]); index++) {
		if (memcmp(cdhash, kLaunchdCacheCDHashes[index], sizeof(cdhash)) == 0) {
			allowed = true;
			break;
		}
	}
	if (traceQuery) {
		printf("HakiOS MiniAMFI: CDHash decision=%s\n", allowed ? "trusted" : "denied");
	}
	if (args->scalarOutputCount != 0) {
		if (args->scalarOutput == NULL) {
			return kIOReturnBadArgument;
		}
		args->scalarOutput[0] = allowed ? 1 : 0;
		for (uint32_t i = 1; i < args->scalarOutputCount; i++) {
			args->scalarOutput[i] = 0;
		}
	}
	return allowed ? kIOReturnSuccess : kIOReturnNotFound;
}

void
MiniAMFIStart(void)
{
	IOService * resources = IOService::getResourceService();
	AppleMobileFileIntegrity * amfi = OSTypeAlloc(AppleMobileFileIntegrity);

	if (resources == NULL || amfi == NULL || !amfi->init() || !amfi->attach(resources)) {
		OSSafeReleaseNULL(amfi);
		printf("HakiOS MiniAMFI: cannot create the service\n");
		return;
	}
	if (!amfi->start(resources)) {
		amfi->detach(resources);
	}
	amfi->release();
}

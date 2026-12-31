set -eu
dep=${XNU_DEPS:?Set XNU_DEPS}
d=$(dirname "$(realpath "$0")")/../.local/kernel
cd "${XNU_TREE:?Set XNU_TREE}"
export XNU_CLANG_DIR=/usr/lib/llvm-20/bin XNU_KERNEL_BUILD=1 PATH="$dep/host/bin:/usr/lib/llvm-20/bin:$PATH" XNUDEPS=$dep XNU_SDK_VERSION=16.5
cd BUILD/obj/DEVELOPMENT_ARM64_BCM2837
name=gmem
flags=$(tr -d '\000' < .LDFLAGS)
${flags% -lcc_kext*} -filelist "$d/$name.list" lastkerneldataconst.o lastkernelconstructor.o nonlto.o version.o -o "$d/$name.unstripped" -lcc_kext $(cat *.link/*linkarchives)
strip -S "$d/$name.unstripped" -o "$d/$name.kernel"
sha256sum "$d/$name.kernel" mach.development.bcm2837

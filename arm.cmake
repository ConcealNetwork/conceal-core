include(TestCXXAcceptsFlag)
include(CheckCXXCompilerFlag)
include(CheckCXXSourceCompiles)
include(CMakePushCheckState)

# ARCH defines the target architecture, either by an explicit identifier or
# one of the following two keywords. By default, ARCH a value of 'native':
# target arch = host arch, binary is not portable. When ARCH is set to the
# string 'default', no -march arg is passed, which creates a binary that is
# portable across processors in the same family as host processor.  In cases
# when ARCH is not set to an explicit identifier, cmake's builtin is used
# to identify the target architecture, to direct logic in this cmake script.
# Since ARCH is a cached variable, it will not be set on first cmake invocation.
if (NOT ARCH_ID)
  if (NOT ARCH OR ARCH STREQUAL "" OR ARCH STREQUAL "native" OR ARCH STREQUAL "default")
    if(CMAKE_SYSTEM_PROCESSOR STREQUAL "")
      set(CMAKE_SYSTEM_PROCESSOR ${CMAKE_HOST_SYSTEM_PROCESSOR})
    endif()
    set(ARCH_ID "${CMAKE_SYSTEM_PROCESSOR}")
  else()
    set(ARCH_ID "${ARCH}")
  endif()
endif()

string(TOLOWER "${ARCH_ID}" ARM_ID)
string(SUBSTRING "${ARM_ID}" 0 3 ARM_TEST)

if (ARM_TEST STREQUAL "arm")
  set(ARM 1)
  string(SUBSTRING "${ARM_ID}" 0 5 ARM_TEST)
  if (ARM_TEST STREQUAL "armv7")
    set(ARM7 1)
  endif()
endif()

if (ARM_ID STREQUAL "aarch64" OR ARM_ID STREQUAL "arm64" OR ARM_ID STREQUAL "armv8-a")
  set(ARM 1)
  set(ARM8 1)
endif()

# Manual ARCH options for ARM
set(ARM_AES_COMPILE_FLAG "")
if(ARM7) # ARMv7 Pi 3/4 32Bit
  CHECK_CXX_ACCEPTS_FLAG("-march=armv7-a" TRY_ARCH)
  if(TRY_ARCH)
    message(STATUS "Setting march=armv7-a for ARMv7")
    set(ARCH_FLAG "-march=armv7-a")
  endif()
elseif(ARM8 AND NOT APPLE) # ARMv8 Linux/Pi 64Bit (keep baseline portable without crypto)
  CHECK_CXX_ACCEPTS_FLAG("-march=armv8-a+fp+simd" TRY_ARCH)
  if(TRY_ARCH)
    message(STATUS "Setting -march=armv8-a+fp+simd for ARMv8")
    set(ARCH_FLAG "-march=armv8-a+fp+simd")
  endif()
endif()

# Probe ARMv8 AES intrinsics and runtime OS feature-query APIs.
# AES flags stay scoped to cn_slow_hash_hard_arm.cpp so baseline code remains
# portable and only runs AES instructions after runtime hw_check_aes().
if(ARM8 AND NOT NO_AES)
  set(_conceal_arm_aes_probe "
#include <arm_neon.h>
int main() {
  uint8x16_t in = vdupq_n_u8(0);
  uint8x16_t key = vdupq_n_u8(0);
  uint8x16_t x = vaeseq_u8(in, key);
  x = vaesmcq_u8(x);
  volatile unsigned char sink = vgetq_lane_u8(x, 0);
  return (int)sink;
}
")

  set(_conceal_has_arm_aes_intrinsics 0)

  cmake_push_check_state(RESET)
  set(CMAKE_REQUIRED_FLAGS "${ARCH_FLAG}")
  check_cxx_source_compiles("${_conceal_arm_aes_probe}" CONCEAL_ARM_AES_DEFAULT)
  cmake_pop_check_state()

  if(CONCEAL_ARM_AES_DEFAULT)
    set(_conceal_has_arm_aes_intrinsics 1)
    set(ARM_AES_COMPILE_FLAG "")
  else()
    cmake_push_check_state(RESET)
    set(CMAKE_REQUIRED_FLAGS "${ARCH_FLAG} -march=armv8-a+fp+simd+aes")
    check_cxx_source_compiles("${_conceal_arm_aes_probe}" CONCEAL_ARM_AES_MARCH_AES)
    cmake_pop_check_state()

    if(CONCEAL_ARM_AES_MARCH_AES)
      set(_conceal_has_arm_aes_intrinsics 1)
      set(ARM_AES_COMPILE_FLAG "-march=armv8-a+fp+simd+aes")
    else()
      cmake_push_check_state(RESET)
      set(CMAKE_REQUIRED_FLAGS "${ARCH_FLAG} -march=armv8-a+crypto")
      check_cxx_source_compiles("${_conceal_arm_aes_probe}" CONCEAL_ARM_AES_MARCH_CRYPTO)
      cmake_pop_check_state()

      if(CONCEAL_ARM_AES_MARCH_CRYPTO)
        set(_conceal_has_arm_aes_intrinsics 1)
        set(ARM_AES_COMPILE_FLAG "-march=armv8-a+crypto")
      endif()
    endif()
  endif()

  if(_conceal_has_arm_aes_intrinsics)
    set(_conceal_sysctlbyname_probe "
#include <stddef.h>
#include <sys/types.h>
#include <sys/sysctl.h>
int main() {
  int val = 0;
  size_t len = sizeof(val);
  return sysctlbyname(\"hw.optional.arm.FEAT_AES\", &val, &len, NULL, 0);
}
")
    set(_conceal_getauxval_probe "
#include <asm/hwcap.h>
#include <sys/auxv.h>
int main() {
  unsigned long caps = getauxval(AT_HWCAP);
  return (caps & HWCAP_AES) ? 0 : 1;
}
")

    cmake_push_check_state(RESET)
    check_cxx_source_compiles("${_conceal_sysctlbyname_probe}" CONCEAL_HAVE_SYSCTLBYNAME)
    check_cxx_source_compiles("${_conceal_getauxval_probe}" CONCEAL_HAVE_GETAUXVAL_HWCAP_AES)
    cmake_pop_check_state()

    if(CONCEAL_HAVE_SYSCTLBYNAME)
      add_definitions(-DHAVE_SYSCTLBYNAME=1)
    endif()
    if(CONCEAL_HAVE_GETAUXVAL_HWCAP_AES)
      add_definitions(-DHAVE_GETAUXVAL_HWCAP_AES=1)
    endif()

    if(CONCEAL_HAVE_SYSCTLBYNAME OR CONCEAL_HAVE_GETAUXVAL_HWCAP_AES)
      add_definitions(-DCONCEAL_ARM_AES_SUPPORTED=1)
      if(ARM_AES_COMPILE_FLAG)
        message(STATUS "ARMv8 hardware AES enabled for cn_slow_hash_hard_arm.cpp (${ARM_AES_COMPILE_FLAG})")
      else()
        message(STATUS "ARMv8 hardware AES enabled for cn_slow_hash_hard_arm.cpp (default target)")
      endif()
    else()
      set(ARM_AES_COMPILE_FLAG "")
      message(STATUS "ARMv8 AES intrinsics available, but no runtime CPU feature API found; falling back to software AES")
    endif()
  else()
    message(STATUS "ARMv8 AES intrinsics unavailable with current compiler; falling back to software AES")
  endif()
endif()

# Check and set fpu and float settings
if(ARM)
  add_definitions(/DARM)
  message(STATUS "Setting FPU Flags for ARM Processors")
  if(NOT ARM8)
    # FPU
    CHECK_CXX_COMPILER_FLAG(-mfpu=neon-vfpv4 CXX_ACCEPTS_NEON_1)
    CHECK_CXX_COMPILER_FLAG(-mfpu=neon-fp-armv8 CXX_ACCEPTS_NEON_2)
    # FLOAT
    CHECK_CXX_ACCEPTS_FLAG(-mfloat-abi=hard CXX_ACCEPTS_MFLOAT_HARD)
  endif()
  if(ARM8 AND NOT APPLE)
    CHECK_CXX_ACCEPTS_FLAG(-mfix-cortex-a53-835769 CXX_ACCEPTS_MFIX_CORTEX_A53_835769)
    CHECK_CXX_ACCEPTS_FLAG(-mfix-cortex-a53-843419 CXX_ACCEPTS_MFIX_CORTEX_A53_843419)
  endif()

  if(ARM7)
    if(CXX_ACCEPTS_NEON_2)
      message(STATUS "Setting mfpu=neon-fp-armv8 for ARMv7")
      set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -mfpu=neon-fp-armv8")
      set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -mfpu=neon-fp-armv8")
    endif()
    if(CXX_ACCEPTS_NEON_1)
      message(STATUS "Setting mfpu=neon-vfpv4 for ARMv7")
      set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -mfpu=neon-vfpv4")
      set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -mfpu=neon-vfpv4")
    endif()
    if(CXX_ACCEPTS_MFLOAT_HARD)
      message(STATUS "Setting Hardware ABI for Floating Point")
      set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -mfloat-abi=hard")
      set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -mfloat-abi=hard")
    endif()
  endif(ARM7)

  if(ARM8 AND NOT APPLE)
    if(CXX_ACCEPTS_MFIX_CORTEX_A53_835769)
      message(STATUS "Enabling Cortex-A53 workaround 835769")
      set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -mfix-cortex-a53-835769")
      set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -mfix-cortex-a53-835769")
    endif()
    if(CXX_ACCEPTS_MFIX_CORTEX_A53_843419)
      message(STATUS "Enabling Cortex-A53 workaround 843419")
      set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -mfix-cortex-a53-843419")
      set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -mfix-cortex-a53-843419")
    endif()
  endif(ARM8 AND NOT APPLE)
endif(ARM)
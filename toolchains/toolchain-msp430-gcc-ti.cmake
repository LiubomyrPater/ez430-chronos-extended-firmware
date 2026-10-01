# Toolchain for openchronos-ng-elf
# Copyright (C) 2017 Alexandre Pretyman

if(DEFINED ENV{MSP430_TI})
  set(MSP430_DIR "$ENV{MSP430_TI}" CACHE PATH "MSP430 root directory")
else()
  set(MSP430_DIR "/usr/local" CACHE PATH "MSP430 root directory")
endif()

# The TI toolchain ships device headers and linker scripts in
# ${MSP430_DIR}/include. Distribution packages (e.g. MSP430_TI=/usr) keep them
# in the compiler's sysroot instead, and ${MSP430_DIR}/include would then pull
# in the host's libc headers (breaking e.g. sizeof(int32_t)), so only add it
# if it actually contains MSP430 headers.
if(EXISTS "${MSP430_DIR}/include/msp430.h")
  include_directories(SYSTEM "${MSP430_DIR}/include")
  set(msp430_support_flags "-L${MSP430_DIR}/include")
else()
  set(msp430_support_flags "")
endif()

set(toolchain_base_path "${MSP430_DIR}/bin/msp430-elf")

# gnu gcc derived toochain configuration
# ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
set(CMAKE_SYSTEM_NAME GNU CACHE INTERNAL "")
set(CMAKE_C_COMPILER   "${toolchain_base_path}-gcc"     CACHE PATH "C compiler")
set(CMAKE_CXX_COMPILER "${toolchain_base_path}-g++"     CACHE PATH "C++ compiler")
set(CMAKE_ASM_COMPILER "${toolchain_base_path}-gcc"     CACHE PATH "assembler" )
set(CMAKE_STRIP        "${toolchain_base_path}-strip"   CACHE PATH "strip" )
set(CMAKE_AR           "${toolchain_base_path}-gcc-ar"  CACHE PATH "archive" )
set(CMAKE_NM           "${toolchain_base_path}-nm"      CACHE PATH "nm" )
set(CMAKE_OBJCOPY      "${toolchain_base_path}-objcopy" CACHE PATH "objcopy" )
set(CMAKE_OBJDUMP      "${toolchain_base_path}-objdump" CACHE PATH "objdump" )
set(CMAKE_RANLIB       "${toolchain_base_path}-ranlib"  CACHE PATH "ranlib" )
set(CMAKE_SIZE         "${toolchain_base_path}-size"    CACHE PATH "size" )

set(CMAKE_C_FLAGS "-mmcu=cc430f6137 -mhwmult=none -Os -g3 -gdwarf-2 -ggdb -Wall -Wl,-Map=output.map -Wl,--gc-sections -fdata-sections -ffunction-sections -finline-limit=1 -fno-force-addr -fno-schedule-insns -fshort-enums ${msp430_support_flags} " CACHE INTERNAL "")


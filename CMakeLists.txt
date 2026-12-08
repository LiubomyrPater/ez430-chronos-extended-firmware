# openchronos-ng-elf project
#
# Copyright (C) 2016 Benjamin Sølberg <benjamin.soelberg@gmail.com>
# Copyright (C) 2017 Alexandre Pretyman <alexandre.pretyman@gmail.com>
#
# http://github.com/BenjaminSoelberg/openchronos-ng-elf
#
# This file is part of openchronos-ng.
#
# openchronos-ng is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# openchronos-ng is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <http://www.gnu.org/licenses/>.

cmake_minimum_required(VERSION 3.13)

if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  set(CMAKE_TOOLCHAIN_FILE ${CMAKE_CURRENT_SOURCE_DIR}/toolchains/toolchain-msp430-gcc-ti.cmake)
endif()

project(openchronos-ng-elf C)

set(openchronos_binary_filename "openchronos.elf")
set(module_config_files
    ${CMAKE_CURRENT_SOURCE_DIR}/config.h
    ${CMAKE_CURRENT_SOURCE_DIR}/modinit.c
)

set(source_files
    ${module_config_files}
    messagebus.c
    openchronos.c
    boot.c
    menu.c

    drivers/lpm.c
    drivers/battery.c
    drivers/acc.c
    drivers/buzzer.c
    drivers/display.c
    drivers/rtca.c
    drivers/rtc_dst.c
    drivers/ports.c
    drivers/dsp.c
    drivers/radio.c
    drivers/ps.c
    drivers/ps_lib.c
    drivers/bmp_ps.c
    drivers/vti_ps.c
    drivers/adc12.c
    drivers/timer.c
    drivers/pmm.c
    drivers/rf1a.c
    drivers/wdt.c

    modules/battery.c
    modules/alarm.c
    modules/event.c
    modules/reset.c
    modules/clock.c
    modules/hashutils.c
    modules/otp.c
    modules/stopwatch.c
    modules/level.c
    modules/githash.c
    modules/backlight.c
    modules/altitude.c
    modules/weather.c
    modules/sync.c
    modules/radio.c
    modules/jam.c
    drivers/rflink.c
    drivers/wbsl.c

    # debug modules (make config: Debug), compiled to nothing when off
    modules/acctest.c
    modules/buzztest.c
    modules/segtest.c
    modules/awake.c
    modules/crashtest.c
    modules/bsldump.c
    modules/wbsltest.c
    modules/resetlog.c
)

add_executable(${openchronos_binary_filename} ${source_files})
target_include_directories(${openchronos_binary_filename} PRIVATE
    . ${CMAKE_CURRENT_BINARY_DIR})

# SimpliciTI: TI's network stack (end device) under TI's own licence, not
# GPL. Only the SimpliciTI set of radio functions uses it (make config);
# the default radio flashing protocol does not. Built when simpliciti/ is
# there; the public repository does not carry it (docs/simpliciti.md).
# 868 MHz band and the CC430 radio; the rest of the configuration (end
# device, one link) is in simpliciti/Applications/configuration/smpl_*config.h
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/simpliciti/Components/nwk/nwk.c)
  target_sources(${openchronos_binary_filename} PRIVATE
      simpliciti/Components/bsp/bsp.c
      simpliciti/Components/mrfi/mrfi.c
      simpliciti/Components/nwk/nwk.c
      simpliciti/Components/nwk/nwk_api.c
      simpliciti/Components/nwk/nwk_frame.c
      simpliciti/Components/nwk/nwk_globals.c
      simpliciti/Components/nwk/nwk_QMgmt.c
      simpliciti/Components/nwk_applications/nwk_freq.c
      simpliciti/Components/nwk_applications/nwk_ioctl.c
      simpliciti/Components/nwk_applications/nwk_join.c
      simpliciti/Components/nwk_applications/nwk_link.c
      simpliciti/Components/nwk_applications/nwk_mgmt.c
      simpliciti/Components/nwk_applications/nwk_ping.c
      simpliciti/Components/nwk_applications/nwk_security.c
  )
  target_include_directories(${openchronos_binary_filename} PRIVATE
      simpliciti
      simpliciti/Components/bsp
      simpliciti/Components/bsp/drivers
      simpliciti/Components/bsp/boards/CC430EM
      simpliciti/Components/mrfi
      simpliciti/Components/nwk
      simpliciti/Components/nwk_applications)
  # READ_SR: the old mspgcc macro the stack uses, not in msp430-elf-gcc
  target_compile_definitions(${openchronos_binary_filename} PRIVATE
      MRFI_CC430 ISM_EU "READ_SR=__get_SR_register()")
endif()
target_link_libraries(${openchronos_binary_filename} m)

# flash_time block of boot.c (time set when flashing) at the top of flash,
# right below the interrupt vectors at 0xff80
target_link_options(${openchronos_binary_filename} PRIVATE
    -Wl,--section-start=.flash_time=0xff6e)

# flash (ROM) and RAM use after every link; too many modules in make config
# stop the build with "region `ROM' overflowed by N bytes"
target_link_options(${openchronos_binary_filename} PRIVATE
    -Wl,--print-memory-usage)

add_custom_command(TARGET ${openchronos_binary_filename} POST_BUILD
  COMMAND
    ${CMAKE_SIZE} "${openchronos_binary_filename}"
  )

find_package(Python3 COMPONENTS Interpreter)
set(PYTHON_EXECUTABLE ${Python3_EXECUTABLE})
if(NOT Python3_Interpreter_FOUND)
  message(WARNING "Python interpreter not found - Python tools disabled")
  file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/githash.h "#define GITHASH \"-------\"\n")
else()
  # git revision for the githash module, updated on every build (the header
  # is only rewritten when the revision changes)
  add_custom_target(githash
      COMMAND
        ${PYTHON_EXECUTABLE}
        ${CMAKE_CURRENT_LIST_DIR}/tools/githash.py
        ${CMAKE_CURRENT_BINARY_DIR}/githash.h
      WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
      BYPRODUCTS ${CMAKE_CURRENT_BINARY_DIR}/githash.h
  )
  add_dependencies(${openchronos_binary_filename} githash)

  # table of the event module from the private events file and melodies/
  # (the header is only rewritten when it changes)
  add_custom_target(events
      COMMAND
        ${PYTHON_EXECUTABLE}
        ${CMAKE_CURRENT_LIST_DIR}/tools/make_events.py
        ${CMAKE_CURRENT_BINARY_DIR}/events_table.h
      WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
      BYPRODUCTS ${CMAKE_CURRENT_BINARY_DIR}/events_table.h
  )
  add_dependencies(${openchronos_binary_filename} events)

  # explicit config target
  add_custom_target(config
      COMMAND
        ${PYTHON_EXECUTABLE}
        ${CMAKE_CURRENT_LIST_DIR}/tools/config.py
      COMMAND
        ${PYTHON_EXECUTABLE}
        ${CMAKE_CURRENT_LIST_DIR}/tools/make_modinit.py
       WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
       USES_TERMINAL
  )


  # config.py runs when there is no config.h yet; never as a build rule
  # for an existing one (CMake reruns a custom command whose command line
  # changed, and that overwrote the user's config.h with defaults).
  # make_modinit.py runs whenever config.h is newer than modinit.c (a
  # changed config.h kept the old module list before).
  if(NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/config.h)
    add_custom_command(
        OUTPUT ${CMAKE_CURRENT_SOURCE_DIR}/config.h
        COMMAND
          ${PYTHON_EXECUTABLE}
          ${CMAKE_CURRENT_LIST_DIR}/tools/config.py
         WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    )
  endif()
  add_custom_command(
      OUTPUT ${CMAKE_CURRENT_SOURCE_DIR}/modinit.c
      COMMAND
        ${PYTHON_EXECUTABLE}
        ${CMAKE_CURRENT_LIST_DIR}/tools/make_modinit.py
      DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/config.h
       WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
  )

  # generate ihex with objcopy
  set(openchronos_hex_filename "openchronos.hex")
  add_custom_command(
      OUTPUT
        ${openchronos_hex_filename}
      COMMAND
        ${CMAKE_OBJCOPY} -O ihex
        ${openchronos_binary_filename}
        ${openchronos_hex_filename}
      WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
      DEPENDS
        ${openchronos_binary_filename}
  )

  # generate ti-txt with srec_cat, or with a python fallback if not available
  set(openchronos_txt_filename "openchronos.txt")
  find_program(srecord_executable "srec_cat")
  if(srecord_executable)
    set(ti_txt_command
        ${srecord_executable}
        ${openchronos_hex_filename} -intel
        -Output ${openchronos_txt_filename} -ti_txt
    )
  else()
    message(STATUS "srec_cat not found: using tools/ihex2titxt.py for ti-txt")
    set(ti_txt_command
        ${PYTHON_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/tools/ihex2titxt.py
        ${openchronos_hex_filename} ${openchronos_txt_filename}
    )
  endif()
  add_custom_command(
      OUTPUT
        ${openchronos_txt_filename}
      COMMAND
        ${ti_txt_command}
      WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
      DEPENDS
        ${openchronos_hex_filename}
  )
  add_custom_target(
      ti-txt
      DEPENDS
        ${openchronos_txt_filename}
  )
  add_custom_target(
      radio-install
      COMMAND
        ${PYTHON_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/contrib/ChronosTool.py
        rfbsl ${openchronos_txt_filename}
      WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
      DEPENDS
        ${openchronos_txt_filename}
      USES_TERMINAL
  )
endif()

find_program(mspdebug_executable "mspdebug")
if(NOT mspdebug_executable)
  message(WARNING
      "mspdebug not found: targets usb-install and usb-debug disabled"
  )
else()
  add_custom_target(usb-install
      COMMAND
        ${mspdebug_executable} rf2500 "prog ${openchronos_binary_filename}"
      WORKING_DIRECTORY
        ${CMAKE_CURRENT_BINARY_DIR}
      DEPENDS
        ${openchronos_binary_filename}
  )

  add_custom_target(usb-debug
      COMMAND
        ${mspdebug_executable} rf2500 "gdb"
      WORKING_DIRECTORY
        ${CMAKE_CURRENT_BINARY_DIR}
      DEPENDS
        ${openchronos_binary_filename}
  )
endif()

find_package(Doxygen)
if(NOT DOXYGEN_FOUND)
  message(WARNING "Doxygen not found: target doc disabled")
else()
  add_custom_target(
      doc
      COMMAND
        ${DOXYGEN_EXECUTABLE} Doxyfile
      WORKING_DIRECTORY
        ${CMAKE_CURRENT_SOURCE_DIR}
  )
endif()

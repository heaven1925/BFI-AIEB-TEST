# CUnit 2.1-3 (LGPL-2.0, external dependency; not redistributed with the package).
#
# Source location, in this order:
#   1. -DAIEB_CUNIT_SOURCE_DIR=<dir containing CUnit/Headers>   (offline / CI cache)
#   2. .tools/cunit/CUnit-2.1-3 inside the package                (scripts/fetch_deps.py)
#   3. download from SourceForge, verified by SHA-256              (FetchContent)
# The library is built from its framework, Basic and Automated sources only.

set(AIEB_CUNIT_SHA256 f5b29137f845bb08b77ec60584fdb728b4e58f1023e6f249a464efa49a40f214)
set(AIEB_CUNIT_URL "https://sourceforge.net/projects/cunit/files/CUnit/2.1-3/CUnit-2.1-3.tar.bz2/download")

if(NOT AIEB_CUNIT_SOURCE_DIR AND EXISTS "${PROJECT_SOURCE_DIR}/.tools/cunit/CUnit-2.1-3/CUnit/Headers")
    set(AIEB_CUNIT_SOURCE_DIR "${PROJECT_SOURCE_DIR}/.tools/cunit/CUnit-2.1-3")
endif()
if(NOT AIEB_CUNIT_SOURCE_DIR)
    include(FetchContent)
    FetchContent_Declare(cunit_src URL ${AIEB_CUNIT_URL} URL_HASH SHA256=${AIEB_CUNIT_SHA256}
                         DOWNLOAD_NAME CUnit-2.1-3.tar.bz2 DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    FetchContent_MakeAvailable(cunit_src)
    set(AIEB_CUNIT_SOURCE_DIR "${cunit_src_SOURCE_DIR}")
endif()
message(STATUS "CUnit source: ${AIEB_CUNIT_SOURCE_DIR}")

set(_cu "${AIEB_CUNIT_SOURCE_DIR}/CUnit")
set(_cu_inc "${CMAKE_BINARY_DIR}/cunit/include")
file(READ "${_cu}/Headers/CUnit.h.in" _cu_h)
string(REPLACE "@VERSION@" "2.1" _cu_h "${_cu_h}")
string(REPLACE "@RELEASE@" "3" _cu_h "${_cu_h}")
# CUnit 2.1-3 maps snprintf to _snprintf for MSVC; MSVC 2015+ provides snprintf (the macro breaks <stdio.h>).
string(REPLACE "#    define snprintf _snprintf" "/* snprintf: provided by the C runtime */" _cu_h "${_cu_h}")
file(WRITE "${_cu_inc}/CUnit/CUnit.h" "${_cu_h}")
foreach(h Automated.h Basic.h CUError.h CUnit_intl.h MyMem.h TestDB.h TestRun.h Util.h Console.h)
    configure_file("${_cu}/Headers/${h}" "${_cu_inc}/CUnit/${h}" COPYONLY)
endforeach()

add_library(cunit STATIC
    ${_cu}/Sources/Framework/CUError.c
    ${_cu}/Sources/Framework/MyMem.c
    ${_cu}/Sources/Framework/TestDB.c
    ${_cu}/Sources/Framework/TestRun.c
    ${_cu}/Sources/Framework/Util.c
    ${_cu}/Sources/Basic/Basic.c
    ${_cu}/Sources/Automated/Automated.c)
target_include_directories(cunit SYSTEM PUBLIC ${_cu_inc} ${_cu_inc}/CUnit)
target_compile_definitions(cunit PRIVATE RELEASE=3)
if(MSVC)
    target_compile_definitions(cunit PRIVATE _CRT_SECURE_NO_WARNINGS)
    target_compile_options(cunit PRIVATE /w)
else()
    target_compile_options(cunit PRIVATE -w)
endif()

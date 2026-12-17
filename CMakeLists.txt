cmake_minimum_required(VERSION 3.10)
project(DVBStreamer5 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(${CMAKE_SOURCE_DIR}/cmake/EmbedWebAssets.cmake)
dvbstreamer5_generate_embedded_web_assets(
    ${CMAKE_SOURCE_DIR}/web/vendor
    ${CMAKE_BINARY_DIR}/generated
    EMBEDDED_WEB_ASSET_SOURCE
)

find_package(OpenSSL REQUIRED)
find_package(Threads REQUIRED)
find_library(DVBSTREAMER5_CRYPT_LIBRARY NAMES crypt)
if(NOT DVBSTREAMER5_CRYPT_LIBRARY)
    message(FATAL_ERROR "libcrypt is required by the imported Newcamd backend (install libcrypt-dev)")
endif()

enable_testing()

# Stage 8/9: production builds use the vendored SRT 1.5.7 source tree
# and statically link it with the OpenSSL EVP crypto backend.
set(DVBSTREAMER5_SRT_SOURCE_DIR "${CMAKE_SOURCE_DIR}/third_party/srt" CACHE PATH
    "Vendored Haivision SRT 1.5.7 source directory")
if(NOT EXISTS "${DVBSTREAMER5_SRT_SOURCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR
        "Vendored SRT 1.5.7 source not found at ${DVBSTREAMER5_SRT_SOURCE_DIR}. "
        "Run ./scripts/vendor_srt_source.sh (or ./install_deps.sh) before configuring.")
endif()
file(STRINGS "${DVBSTREAMER5_SRT_SOURCE_DIR}/CMakeLists.txt" _dvbstreamer5_srt_version_line
     REGEX "SRT_VERSION[ \t]+1[.]5[.]7" LIMIT_COUNT 1)
if(NOT _dvbstreamer5_srt_version_line)
    message(FATAL_ERROR "third_party/srt is not the locked SRT 1.5.7 source tree")
endif()
set(LIBSRT_ENABLE_IMPORT_VARIABLES 1)
set(LIBSRT_ENABLE_SHARED OFF)
set(LIBSRT_ENABLE_STATIC ON)
set(LIBSRT_ENABLE_APPS OFF)
set(LIBSRT_ENABLE_EXAMPLES OFF)
set(LIBSRT_ENABLE_TESTING OFF)
set(LIBSRT_ENABLE_UNITTESTS OFF)
set(LIBSRT_ENABLE_BONDING OFF)
set(LIBSRT_ENABLE_ENCRYPTION ON)
set(LIBSRT_ENABLE_STDCXX_SYNC ON)
set(LIBSRT_ENABLE_LOGGING ON)
set(LIBSRT_ENABLE_HEAVY_LOGGING OFF)
set(LIBSRT_ENABLE_HAICRYPT_LOGGING OFF)
set(LIBSRT_ENABLE_CXX_DEPS OFF)
set(LIBSRT_USE_ENCLIB "openssl-evp")
set(LIBSRT_USE_OPENSSL_PC OFF)
set(LIBSRT_USE_CXX_STD "17")
set(LIBSRT_SRT_USE_OPENSSL_STATIC_LIBS OFF)
set(LIBSRT_ENABLE_SHOW_PROJECT_CONFIG OFF)
add_subdirectory("${DVBSTREAMER5_SRT_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/third_party/srt" EXCLUDE_FROM_ALL)
if(NOT TARGET srt_static)
    message(FATAL_ERROR "Vendored SRT 1.5.7 did not create the expected srt_static target")
endif()

add_library(dvbstreamer5_boost_headers INTERFACE)
target_include_directories(dvbstreamer5_boost_headers INTERFACE
    ${CMAKE_SOURCE_DIR}/third_party/boost
)
target_compile_definitions(dvbstreamer5_boost_headers INTERFACE
    BOOST_ERROR_CODE_HEADER_ONLY
)

add_library(dvbstreamer5_jsoncpp STATIC
    third_party/jsoncpp/jsoncpp.cpp
)
target_include_directories(dvbstreamer5_jsoncpp PUBLIC
    ${CMAKE_SOURCE_DIR}/third_party
)
set_target_properties(dvbstreamer5_jsoncpp PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(dvbstreamer5_http_client STATIC
    src/NativeHttpClient.cpp
)
target_include_directories(dvbstreamer5_http_client PUBLIC
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/third_party
)
target_compile_definitions(dvbstreamer5_http_client PUBLIC CPPHTTPLIB_OPENSSL_SUPPORT)
target_link_libraries(dvbstreamer5_http_client PUBLIC
    OpenSSL::SSL
    OpenSSL::Crypto
    Threads::Threads
)
if(WIN32)
    target_link_libraries(dvbstreamer5_http_client PUBLIC ws2_32)
endif()

add_subdirectory(third_party/twolame)
add_subdirectory(third_party/libdvbcsa)

set(DVBSTREAMER5_AC3_INCLUDE_DIR "${CMAKE_SOURCE_DIR}/third_party/codec-ac3/src")
if(NOT EXISTS "${DVBSTREAMER5_AC3_INCLUDE_DIR}/AC3Decoder.h")
    message(FATAL_ERROR
        "Vendored native AC-3 decoder is missing at "
        "${DVBSTREAMER5_AC3_INCLUDE_DIR}/AC3Decoder.h")
endif()
message(STATUS "Native AC-3 decoder: enabled (vendored codec-ac3, MIT)")

# Stage 9: codec backends are project-local static libraries built from
# locked vendored source snapshots. There is intentionally no runtime codec
# dlopen fallback.
set(DVBSTREAMER5_CODEC_PREFIX "${CMAKE_SOURCE_DIR}/third_party/native-codecs-prefix" CACHE PATH
    "Static native codec prefix produced by scripts/build_native_codecs.sh")
set(_codec_headers
    "${DVBSTREAMER5_CODEC_PREFIX}/include/wels/codec_api.h"
    "${DVBSTREAMER5_CODEC_PREFIX}/include/ittiam-avc/ih264d.h"
    "${DVBSTREAMER5_CODEC_PREFIX}/include/libde265/de265.h"
    "${DVBSTREAMER5_CODEC_PREFIX}/include/kvazaar.h"
    "${DVBSTREAMER5_CODEC_PREFIX}/include/fdk-aac/aacdecoder_lib.h"
    "${DVBSTREAMER5_CODEC_PREFIX}/include/fdk-aac/aacenc_lib.h"
    "${DVBSTREAMER5_CODEC_PREFIX}/include/ittiam-mpeg2/impeg2d.h"
    "${DVBSTREAMER5_CODEC_PREFIX}/include/pl_mpeg/pl_mpeg.h")
foreach(_h IN LISTS _codec_headers)
    if(NOT EXISTS "${_h}")
        message(FATAL_ERROR "Native codec header missing: ${_h}. Run ./scripts/vendor_native_codecs.sh && ./scripts/build_native_codecs.sh")
    endif()
endforeach()
function(dvbstreamer5_import_static_codec target filename)
    set(_path "${DVBSTREAMER5_CODEC_PREFIX}/lib/${filename}")
    if(NOT EXISTS "${_path}")
        message(FATAL_ERROR "Native codec static library missing: ${_path}. Run ./scripts/build_native_codecs.sh")
    endif()
    add_library(${target} STATIC IMPORTED GLOBAL)
    set_target_properties(${target} PROPERTIES IMPORTED_LOCATION "${_path}")
endfunction()
dvbstreamer5_import_static_codec(dvbstreamer5_openh264 libopenh264.a)
dvbstreamer5_import_static_codec(dvbstreamer5_avcdec libavcdec.a)
dvbstreamer5_import_static_codec(dvbstreamer5_de265 libde265.a)
dvbstreamer5_import_static_codec(dvbstreamer5_kvazaar libkvazaar.a)
dvbstreamer5_import_static_codec(dvbstreamer5_fdkaac libfdk-aac.a)
dvbstreamer5_import_static_codec(dvbstreamer5_mpeg2dec libmpeg2dec.a)
set(DVBSTREAMER5_CODEC_SOURCE src/media/NativeCodecVendored.cpp)
set(DVBSTREAMER5_CODEC_LIBRARIES
    dvbstreamer5_openh264 dvbstreamer5_avcdec
    dvbstreamer5_de265 dvbstreamer5_kvazaar
    dvbstreamer5_fdkaac dvbstreamer5_mpeg2dec)

add_library(dvbstreamer5_media_core
    src/media/CbrTsPacer.cpp
    src/media/MpegTsRemapper.cpp
    src/media/DvbEpgCollector.cpp
    src/media/NativeMpegTsMux.cpp
    ${DVBSTREAMER5_CODEC_SOURCE}
    src/media/NativeIttiamAvc.cpp
    src/media/NativeFfmpegAvcDecoder.cpp
    src/media/NativeAc3Decoder.cpp
    src/media/NativeHardwareCodec.cpp
    src/media/NativeIntelHardwareDecoder.cpp
    src/media/NativeIntelZeroCopy.cpp
    src/media/NativeNvidiaZeroCopy.cpp
    src/media/NativeTickerOverlay.cpp
    src/media/NativeVideoProcessing.cpp
    src/media/NativeTranscoderPipeline.cpp
    src/media/NativeTestPatternSource.cpp
    src/media/Mp2Encoder.cpp
    src/media/Mp3Encoder.cpp
    src/media/TransportStream.cpp
    src/media/RtpMpegTs.cpp
    src/media/UdpSocket.cpp
    src/media/LinuxDvbInput.cpp
    src/media/SharedDvbInputPool.cpp
    src/media/NativePreviewHub.cpp
    src/media/NativeHlsInput.cpp
    src/media/NativeHlsSegmenter.cpp
    src/media/NativeSampleAes.cpp
    src/media/NativeTsDemux.cpp
    src/media/NativeCmaf.cpp
    src/media/NativeRtspTransport.cpp
    src/media/NativeRtmpTransport.cpp
    src/media/NativeSrtTransport.cpp
    src/media/NativeUdpRelay.cpp
    src/media/PcrVbrUdpOutputWorker.cpp
)
target_include_directories(dvbstreamer5_media_core
    PUBLIC ${CMAKE_SOURCE_DIR}/src
    PRIVATE
        ${DVBSTREAMER5_CODEC_PREFIX}/include
        ${DVBSTREAMER5_CODEC_PREFIX}/include/ittiam-mpeg2
        ${DVBSTREAMER5_AC3_INCLUDE_DIR}
)
target_link_libraries(dvbstreamer5_media_core PUBLIC
    Threads::Threads
    dvbstreamer5_http_client
    dvbstreamer5_jsoncpp
    srt_static
    OpenSSL::Crypto
)
target_link_libraries(dvbstreamer5_media_core PRIVATE
    dvbstreamer5_twolame
    ${DVBSTREAMER5_CODEC_LIBRARIES}
    ${CMAKE_DL_LIBS}
    m
)
# Optional FreeType rasterizer for the scheduled broadcast ticker.
# When disabled, legacy transcoding builds and media paths remain unchanged.
find_package(Freetype QUIET)
if(FREETYPE_FOUND)
    target_compile_definitions(dvbstreamer5_media_core PRIVATE DVBSTREAMER5_HAVE_FREETYPE=1)
    target_link_libraries(dvbstreamer5_media_core PRIVATE Freetype::Freetype)
    message(STATUS "Ticker overlay: FreeType enabled (system fonts via fontconfig)")
else()
    message(STATUS "Ticker overlay: disabled (install libfreetype-dev fontconfig)")
endif()

# Optional FFmpeg/libavcodec H.264 *decoder* for interlaced broadcast
# AVC. This is a per-tile opt-in, and does not touch native encoders or
# NVIDIA/Intel hardware backends. Builds without FFmpeg headers remain valid.
option(DVBSTREAMER5_ENABLE_FFMPEG_AVC "Enable optional libavcodec H.264 software decoder" ON)
if(DVBSTREAMER5_ENABLE_FFMPEG_AVC)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(DVBSTREAMER5_FFMPEG QUIET IMPORTED_TARGET
            libavcodec libavutil)
    endif()
endif()
if(DVBSTREAMER5_ENABLE_FFMPEG_AVC AND DVBSTREAMER5_FFMPEG_FOUND)
    target_compile_definitions(dvbstreamer5_media_core PRIVATE DVBSTREAMER5_HAVE_FFMPEG_AVC=1)
    target_link_libraries(dvbstreamer5_media_core PRIVATE
        PkgConfig::DVBSTREAMER5_FFMPEG)
    message(STATUS "Optional H.264 software decoder: FFmpeg/libavcodec enabled")
else()
    message(STATUS "Optional H.264 software decoder: FFmpeg unavailable (install libavcodec-dev libavutil-dev)")
endif()

# Optional direct LAME MPEG-1 Layer III encoder (not a media framework).
# Keep AAC/MP2-only builds possible if the development package is absent.
find_path(DVBSTREAMER5_MP3LAME_INCLUDE_DIR NAMES lame/lame.h)
find_library(DVBSTREAMER5_MP3LAME_LIBRARY NAMES mp3lame)
if(DVBSTREAMER5_MP3LAME_INCLUDE_DIR AND DVBSTREAMER5_MP3LAME_LIBRARY)
    target_compile_definitions(dvbstreamer5_media_core PRIVATE DVBSTREAMER5_HAVE_MP3LAME=1)
    target_include_directories(dvbstreamer5_media_core PRIVATE ${DVBSTREAMER5_MP3LAME_INCLUDE_DIR})
    target_link_libraries(dvbstreamer5_media_core PRIVATE ${DVBSTREAMER5_MP3LAME_LIBRARY})
    message(STATUS "Native MP3 encoder: LAME enabled")
else()
    message(STATUS "Native MP3 encoder: disabled (install libmp3lame-dev and reconfigure)")
endif()
if(WIN32)
    target_link_libraries(dvbstreamer5_media_core PUBLIC ws2_32)
endif()

# Hardware encoders are enabled by default. A backend is compiled when its
# native SDK headers/libraries are available on the build host.
option(DVBSTREAMER5_ENABLE_VAAPI "Enable native VAAPI hardware backend when available" ON)
option(DVBSTREAMER5_ENABLE_INTEL_QSV "Enable native Intel oneVPL/QSV backend when available" ON)
option(DVBSTREAMER5_ENABLE_NVENC "Enable native NVIDIA NVENC backend when available" ON)

# Optional direct hardware video backends. These are vendor/OS APIs, not media frameworks.
# CPU codecs remain fully self-contained when the SDK headers are absent.

# Direct libva backend for legacy Intel generations (for example Haswell/i965)
# where the modern oneVPL GPU runtime exposes no implementation.
if(DVBSTREAMER5_ENABLE_VAAPI)
    find_path(DVBSTREAMER5_VA_INCLUDE_DIR NAMES va/va.h)
    find_library(DVBSTREAMER5_VA_LIBRARY NAMES va)
    find_library(DVBSTREAMER5_VA_DRM_LIBRARY NAMES va-drm)
endif()
if(DVBSTREAMER5_ENABLE_VAAPI AND DVBSTREAMER5_VA_INCLUDE_DIR AND DVBSTREAMER5_VA_LIBRARY AND DVBSTREAMER5_VA_DRM_LIBRARY)
    target_compile_definitions(dvbstreamer5_media_core PRIVATE DVBSTREAMER5_HAVE_VAAPI=1)
    target_include_directories(dvbstreamer5_media_core PRIVATE ${DVBSTREAMER5_VA_INCLUDE_DIR})
    target_link_libraries(dvbstreamer5_media_core PRIVATE
        ${DVBSTREAMER5_VA_LIBRARY}
        ${DVBSTREAMER5_VA_DRM_LIBRARY}
    )
    message(STATUS "Native Intel VAAPI backend: enabled (direct libva)")
else()
    message(STATUS "Native Intel VAAPI backend: disabled (install libva-dev)")
endif()

if(DVBSTREAMER5_ENABLE_INTEL_QSV)
    find_path(DVBSTREAMER5_VPL_INCLUDE_DIR NAMES vpl/mfxdispatcher.h)
    find_library(DVBSTREAMER5_VPL_LIBRARY NAMES vpl)
endif()
if(DVBSTREAMER5_ENABLE_INTEL_QSV AND DVBSTREAMER5_VPL_INCLUDE_DIR AND DVBSTREAMER5_VPL_LIBRARY AND EXISTS "${DVBSTREAMER5_VPL_INCLUDE_DIR}/vpl/mfxvideo.h")
    target_compile_definitions(dvbstreamer5_media_core PRIVATE DVBSTREAMER5_HAVE_VPL=1)
    target_include_directories(dvbstreamer5_media_core PRIVATE ${DVBSTREAMER5_VPL_INCLUDE_DIR})
    target_link_libraries(dvbstreamer5_media_core PRIVATE ${DVBSTREAMER5_VPL_LIBRARY})
    message(STATUS "Native Intel QSV/VAAPI backend: enabled via oneVPL")
else()
    message(STATUS "Native Intel QSV/VAAPI backend: disabled (install libvpl-dev)")
endif()

if(DVBSTREAMER5_ENABLE_NVENC)
    # Prefer the pinned vendored headers so portable/release builds cannot
    # silently lose NVENC/NVDEC support when the build host lacks
    # libffmpeg-nvenc-dev. SDK 13.0 is intentionally pinned for compatibility
    # with NVIDIA 570/580 drivers used by Pascal/Maxwell systems.
    set(DVBSTREAMER5_NV_CODEC_VENDOR_INCLUDE
        "${CMAKE_SOURCE_DIR}/third_party/nv-codec-headers/include")

    find_path(DVBSTREAMER5_NVENC_INCLUDE_DIR
        NAMES nvEncodeAPI.h
        PATHS "${DVBSTREAMER5_NV_CODEC_VENDOR_INCLUDE}"
        PATH_SUFFIXES ffnvcodec
        NO_DEFAULT_PATH)
    find_path(DVBSTREAMER5_NVDEC_INCLUDE_DIR
        NAMES dynlink_nvcuvid.h
        PATHS "${DVBSTREAMER5_NV_CODEC_VENDOR_INCLUDE}"
        PATH_SUFFIXES ffnvcodec
        NO_DEFAULT_PATH)

    # Keep a system-header fallback for developer builds if the vendored tree
    # is intentionally removed.
    if(NOT DVBSTREAMER5_NVENC_INCLUDE_DIR)
        find_path(DVBSTREAMER5_NVENC_INCLUDE_DIR
            NAMES nvEncodeAPI.h PATH_SUFFIXES ffnvcodec nvcodec)
    endif()
    if(NOT DVBSTREAMER5_NVDEC_INCLUDE_DIR)
        find_path(DVBSTREAMER5_NVDEC_INCLUDE_DIR
            NAMES dynlink_nvcuvid.h PATH_SUFFIXES ffnvcodec nvcodec)
    endif()
endif()
if(DVBSTREAMER5_ENABLE_NVENC AND DVBSTREAMER5_NVENC_INCLUDE_DIR)
    target_compile_definitions(dvbstreamer5_media_core PRIVATE DVBSTREAMER5_HAVE_NVENC_HEADERS=1)
    target_include_directories(dvbstreamer5_media_core PRIVATE ${DVBSTREAMER5_NVENC_INCLUDE_DIR})
    message(STATUS "Native NVIDIA NVENC backend: enabled (runtime loaded dynamically)")
else()
    message(STATUS "Native NVIDIA NVENC backend: disabled (nvEncodeAPI.h not found)")
endif()
if(DVBSTREAMER5_ENABLE_NVENC AND DVBSTREAMER5_NVENC_INCLUDE_DIR AND
   DVBSTREAMER5_NVDEC_INCLUDE_DIR AND
   EXISTS "${DVBSTREAMER5_NVDEC_INCLUDE_DIR}/dynlink_cuda.h" AND
   EXISTS "${DVBSTREAMER5_NVDEC_INCLUDE_DIR}/dynlink_cuviddec.h" AND
   EXISTS "${DVBSTREAMER5_NVDEC_INCLUDE_DIR}/dynlink_nvcuvid.h")
    target_compile_definitions(dvbstreamer5_media_core PRIVATE DVBSTREAMER5_HAVE_NVDEC_HEADERS=1)
    target_include_directories(dvbstreamer5_media_core PRIVATE ${DVBSTREAMER5_NVDEC_INCLUDE_DIR})
    message(STATUS "Native NVIDIA NVDEC->CUDA->NVENC zero-copy backend: enabled (runtime loaded dynamically)")
else()
    message(STATUS "Native NVIDIA NVDEC->CUDA->NVENC zero-copy backend: disabled (NVDEC dynlink headers not found)")
endif()

include_directories(
    ${CMAKE_SOURCE_DIR}/src
)


option(DVBSTREAMER5_REQUIRE_PORTABLE_HW
    "Require all portable hardware video backends" OFF)

if(DVBSTREAMER5_REQUIRE_PORTABLE_HW)
    if(NOT DVBSTREAMER5_ENABLE_VAAPI OR
       NOT DVBSTREAMER5_VA_INCLUDE_DIR OR
       NOT DVBSTREAMER5_VA_LIBRARY OR
       NOT DVBSTREAMER5_VA_DRM_LIBRARY)
        message(FATAL_ERROR "Portable requires VAAPI")
    endif()

    if(NOT DVBSTREAMER5_ENABLE_INTEL_QSV OR
       NOT DVBSTREAMER5_VPL_INCLUDE_DIR OR
       NOT DVBSTREAMER5_VPL_LIBRARY OR
       NOT EXISTS "${DVBSTREAMER5_VPL_INCLUDE_DIR}/vpl/mfxvideo.h")
        message(FATAL_ERROR "Portable requires Intel oneVPL/QSV")
    endif()

    if(NOT DVBSTREAMER5_ENABLE_NVENC OR
       NOT DVBSTREAMER5_NVENC_INCLUDE_DIR OR
       NOT EXISTS "${DVBSTREAMER5_NVENC_INCLUDE_DIR}/nvEncodeAPI.h")
        message(FATAL_ERROR "Portable requires NVIDIA NVENC")
    endif()

    if(NOT DVBSTREAMER5_NVDEC_INCLUDE_DIR OR
       NOT EXISTS "${DVBSTREAMER5_NVDEC_INCLUDE_DIR}/dynlink_cuda.h" OR
       NOT EXISTS "${DVBSTREAMER5_NVDEC_INCLUDE_DIR}/dynlink_cuviddec.h" OR
       NOT EXISTS "${DVBSTREAMER5_NVDEC_INCLUDE_DIR}/dynlink_nvcuvid.h")
        message(FATAL_ERROR "Portable requires NVIDIA NVDEC")
    endif()

    message(STATUS "Universal Portable hardware requirements: PASS")
endif()

# Newcamd is a loadable CA backend, not part of the main executable.
add_library(dvbstreamer5_ca_newcamd SHARED
    src/ca/backends/newcamd/NewcamdPlugin.cpp
    src/ca/backends/newcamd/NewcamdClient.cpp
)
target_include_directories(dvbstreamer5_ca_newcamd PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/third_party
)
target_link_libraries(dvbstreamer5_ca_newcamd PRIVATE
    dvbstreamer5_boost_headers
    dvbstreamer5_jsoncpp
    dvbstreamer5_dvbcsa
    OpenSSL::Crypto
    ${DVBSTREAMER5_CRYPT_LIBRARY}
    Threads::Threads
)
set_target_properties(dvbstreamer5_ca_newcamd PROPERTIES
    PREFIX ""
    OUTPUT_NAME "dvbstreamer5-ca-newcamd"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/ca-plugins"
)

# V10.8.459: optional TSDecrypt CA backend, isolated per-service worker.
# It prefers the portable bin/tsdecrypt executable; host binaries are fallbacks.
# It never starts unless a tile explicitly selects backend_id=tsdecrypt.
add_library(dvbstreamer5_ca_tsdecrypt SHARED
    src/ca/backends/tsdecrypt/TsdecryptPlugin.cpp
)
target_include_directories(dvbstreamer5_ca_tsdecrypt PRIVATE
    ${CMAKE_SOURCE_DIR}/src
)
target_link_libraries(dvbstreamer5_ca_tsdecrypt PRIVATE
    dvbstreamer5_jsoncpp
    Threads::Threads
)
set_target_properties(dvbstreamer5_ca_tsdecrypt PROPERTIES
    PREFIX ""
    OUTPUT_NAME "dvbstreamer5-ca-tsdecrypt"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/ca-plugins"
)

# V10.8.475: BISS-1 (Mode 1) fixed-CW CA backend for authorized feeds.
add_library(dvbstreamer5_ca_biss SHARED
    src/ca/backends/biss/BissPlugin.cpp
)
target_include_directories(dvbstreamer5_ca_biss PRIVATE
    ${CMAKE_SOURCE_DIR}/src
)
target_link_libraries(dvbstreamer5_ca_biss PRIVATE
    dvbstreamer5_jsoncpp
    dvbstreamer5_dvbcsa
    Threads::Threads
)
set_target_properties(dvbstreamer5_ca_biss PROPERTIES
    PREFIX ""
    OUTPUT_NAME "dvbstreamer5-ca-biss1"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/ca-plugins"
)
add_executable(dvbstreamer5_biss1_test tests/test_biss1.cpp)
target_include_directories(dvbstreamer5_biss1_test PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/third_party/libdvbcsa/src
)
target_link_libraries(dvbstreamer5_biss1_test PRIVATE
    dvbstreamer5_ca_biss dvbstreamer5_dvbcsa
)
add_test(NAME biss1_descrambling COMMAND dvbstreamer5_biss1_test)

# V10.8.482: independent BISS2 Mode 1/E AES-128/CISSA backend.
add_library(dvbstreamer5_ca_biss2 SHARED
    src/ca/backends/biss/Biss2Plugin.cpp
)
target_include_directories(dvbstreamer5_ca_biss2 PRIVATE
    ${CMAKE_SOURCE_DIR}/src
)
target_link_libraries(dvbstreamer5_ca_biss2 PRIVATE
    dvbstreamer5_jsoncpp
    OpenSSL::Crypto
    Threads::Threads
)
set_target_properties(dvbstreamer5_ca_biss2 PROPERTIES
    PREFIX ""
    OUTPUT_NAME "dvbstreamer5-ca-biss2"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/ca-plugins"
)
add_executable(dvbstreamer5_biss2_test tests/test_biss2.cpp)
target_include_directories(dvbstreamer5_biss2_test PRIVATE
    ${CMAKE_SOURCE_DIR}/src
)
target_link_libraries(dvbstreamer5_biss2_test PRIVATE
    dvbstreamer5_ca_biss2 OpenSSL::Crypto
)
add_test(NAME biss2_cissa_descrambling COMMAND dvbstreamer5_biss2_test)

# V10.8.483: round-trip and append-only migration from Astra/Flussonic.
add_executable(dvbstreamer5_external_config_transfer_test
    tests/test_external_config_transfer.cpp)
target_include_directories(dvbstreamer5_external_config_transfer_test PRIVATE
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/third_party)
target_link_libraries(dvbstreamer5_external_config_transfer_test PRIVATE
    dvbstreamer5_jsoncpp)
add_test(NAME external_config_transfer
    COMMAND dvbstreamer5_external_config_transfer_test)

# V539: two synthetic DVB services share a TP and keep distinct PID/SID/URI options.
add_executable(dvbstreamer5_tp_editor_test tests/test_dvb_transponder_edit_v539.cpp)
target_include_directories(dvbstreamer5_tp_editor_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
add_test(NAME dvb_transponder_uri_edit COMMAND dvbstreamer5_tp_editor_test)

# V537: standalone healthy-origin load balancing / failover emulator.
add_executable(dvbstreamer5_cluster_routing_test tests/test_cluster_routing_v537.cpp)
target_include_directories(dvbstreamer5_cluster_routing_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
add_test(NAME cluster_routing_emulator COMMAND dvbstreamer5_cluster_routing_test)

# V536: secure peer storage and virtual cluster identity, no hardware required.
add_executable(dvbstreamer5_cluster_test tests/test_cluster_peering_v536.cpp)
target_include_directories(dvbstreamer5_cluster_test PRIVATE
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/third_party)
target_link_libraries(dvbstreamer5_cluster_test PRIVATE
    dvbstreamer5_jsoncpp OpenSSL::Crypto)
add_test(NAME cluster_peer_storage COMMAND dvbstreamer5_cluster_test)

# V534: packet-level T2-MI PID, CRC and BBFRAME inner TS recovery.
add_executable(dvbstreamer5_t2mi_test tests/test_t2mi_inner_ts.cpp)
target_include_directories(dvbstreamer5_t2mi_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
add_test(NAME t2mi_inner_ts COMMAND dvbstreamer5_t2mi_test)

# V10.8.460: key-free TSDecrypt ECM report parsing and clear PES validation.
add_executable(dvbstreamer5_tsdecrypt_telemetry_test
    tests/test_tsdecrypt_telemetry.cpp)
add_test(NAME tsdecrypt_safe_telemetry
    COMMAND dvbstreamer5_tsdecrypt_telemetry_test)

# V568: deterministic EIT Actual/Other, SID/TSID/ONID and CRC.
add_executable(dvbstreamer5_epg_udp_eit_test
    tests/test_epg_udp_eit.cpp src/DvbEitOutput.cpp)
target_include_directories(dvbstreamer5_epg_udp_eit_test PRIVATE
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/third_party)
target_link_libraries(dvbstreamer5_epg_udp_eit_test PRIVATE dvbstreamer5_jsoncpp)
add_test(NAME epg_udp_eit_wisi COMMAND dvbstreamer5_epg_udp_eit_test)

# V586: real loopback UDP smoke test: paced MPEG-TS CBR and EIT vs NULL.
add_executable(dvbstreamer5_epg_udp_cbr_test
    tests/test_epg_udp_cbr_v586.cpp src/DvbEitOutput.cpp src/EpgUdpOutput.cpp)
target_include_directories(dvbstreamer5_epg_udp_cbr_test PRIVATE
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/third_party)
target_link_libraries(dvbstreamer5_epg_udp_cbr_test PRIVATE
    dvbstreamer5_jsoncpp Threads::Threads)
add_test(NAME epg_udp_cbr_wisi COMMAND dvbstreamer5_epg_udp_cbr_test)

# V588: sanitized single-tile clipboard emulation, no production media devices.
add_executable(dvbstreamer5_tile_clipboard_test tests/test_tile_clipboard_transfer_v588.cpp)
target_include_directories(dvbstreamer5_tile_clipboard_test PRIVATE
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/third_party)
target_link_libraries(dvbstreamer5_tile_clipboard_test PRIVATE dvbstreamer5_jsoncpp)
add_test(NAME tile_clipboard_safe_transfer COMMAND dvbstreamer5_tile_clipboard_test)

# V593: root-only OSCam-mini single-reader control, with fake Unix socket.
add_executable(dvbstreamer5_oscam_reader_control_test tests/test_oscam_reader_control_v593.cpp)
target_include_directories(dvbstreamer5_oscam_reader_control_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(dvbstreamer5_oscam_reader_control_test PRIVATE Threads::Threads)
add_test(NAME oscam_reader_restart_ipc COMMAND dvbstreamer5_oscam_reader_control_test)

# V590: emulate two UDP channels + one HTTP channel on one DVB-T2 mux.
# Also guard distinct PLPs/muxes and unchanged satellite frontend isolation.
add_executable(dvbstreamer5_shared_dvb_t2_key_test tests/test_shared_dvb_t2_key_v590.cpp)
target_include_directories(dvbstreamer5_shared_dvb_t2_key_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
add_test(NAME shared_dvb_t2_mixed_outputs COMMAND dvbstreamer5_shared_dvb_t2_key_test)

# V10.8.563: bounded, opt-in iCAM Newcamd grace with expiry regression tests.
add_executable(dvbstreamer5_oscam_newcamd_grace_test
    tests/test_oscam_newcamd_grace.c)
add_test(NAME oscam_newcamd_grace
    COMMAND dvbstreamer5_oscam_newcamd_grace_test)

# V10.8.560: opt-in Newcamd reader ECM latency telemetry, no CW/ECM payloads.
add_executable(dvbstreamer5_oscam_ecm_latency_test
    tests/test_oscam_ecm_latency.c)
add_test(NAME oscam_ecm_latency
    COMMAND dvbstreamer5_oscam_ecm_latency_test)
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    add_test(NAME oscam_ecm_latency_analyzer
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_SOURCE_DIR}/tests/test_oscam_ecm_latency_analyzer.py)
endif()

# V10.8.463: deterministic recovery policy for opt-in external TSDecrypt.
add_executable(dvbstreamer5_tsdecrypt_recovery_test
    tests/test_tsdecrypt_recovery.cpp)
add_test(NAME tsdecrypt_recovery
    COMMAND dvbstreamer5_tsdecrypt_recovery_test)

# V10.8.474: CW acquisition grace/evidence health policy.
add_executable(dvbstreamer5_tsdecrypt_cw_health_test
    tests/test_tsdecrypt_cw_health.cpp)
add_test(NAME tsdecrypt_cw_health
    COMMAND dvbstreamer5_tsdecrypt_cw_health_test)

# V10.8.471: experiment to keep the last valid ECM PID on transient errors.
add_executable(dvbstreamer5_tsdecrypt_ecm_pid_policy_test
    tests/test_tsdecrypt_ecm_pid_policy.c)
add_test(NAME tsdecrypt_ecm_pid_policy
    COMMAND dvbstreamer5_tsdecrypt_ecm_pid_policy_test)

# V10.8.481: evidence-gated persistent ECM PID learning and safe AUTO fallback.
add_executable(dvbstreamer5_tsdecrypt_pid_learning_test
    tests/test_tsdecrypt_pid_learning.cpp)
add_test(NAME tsdecrypt_pid_learning
    COMMAND dvbstreamer5_tsdecrypt_pid_learning_test)
add_executable(dvbstreamer5_tsdecrypt_pid_store_test
    tests/test_tsdecrypt_pid_store.cpp)
target_link_libraries(dvbstreamer5_tsdecrypt_pid_store_test PRIVATE
    dvbstreamer5_jsoncpp)
add_test(NAME tsdecrypt_pid_store
    COMMAND dvbstreamer5_tsdecrypt_pid_store_test)

# V10.8.472: bounded exact-ECM in-memory CW broker (no external key export).
add_executable(dvbstreamer5_shared_cw_broker_test
    tests/test_shared_cw_broker.cpp)
add_test(NAME shared_cw_broker
    COMMAND dvbstreamer5_shared_cw_broker_test)

# V10.8.459: ensure forked TSDecrypt does not retain HTTP/server sockets.
add_executable(dvbstreamer5_tsdecrypt_fd_isolation_test
    tests/test_tsdecrypt_fd_isolation.cpp)
add_test(NAME tsdecrypt_fd_isolation
    COMMAND dvbstreamer5_tsdecrypt_fd_isolation_test)

# V326: audio PID track selection and PMT codec/language discovery.
add_executable(dvbstreamer5_audio_track_test
    tests/test_audio_track_selection.cpp
    src/DvbSubtitlePassthrough.cpp)
target_include_directories(dvbstreamer5_audio_track_test PRIVATE
    ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(dvbstreamer5_audio_track_test PRIVATE
    dvbstreamer5_media_core)
add_test(NAME audio_track_selection COMMAND dvbstreamer5_audio_track_test)

# V325: isolated 25-fps source-cadence detection regression.
add_executable(dvbstreamer5_video_cadence_test tests/test_video_source_cadence.cpp)
target_include_directories(dvbstreamer5_video_cadence_test PRIVATE
    ${CMAKE_SOURCE_DIR}/src)
add_test(NAME video_source_cadence COMMAND dvbstreamer5_video_cadence_test)

# V486: portable regression for pixel-exact CPU-SIMD I420 upscaling.
add_executable(dvbstreamer5_native_scaler_simd_test
    tests/test_native_scaler_simd.cpp)
target_include_directories(dvbstreamer5_native_scaler_simd_test PRIVATE
    ${CMAKE_SOURCE_DIR}/src)
add_test(NAME native_scaler_simd COMMAND dvbstreamer5_native_scaler_simd_test)

# Live ticker regression checks (no streams, sockets or devices required).
add_executable(dvbstreamer5_ticker_test tests/ticker/test_ticker.cpp)
target_link_libraries(dvbstreamer5_ticker_test PRIVATE
    dvbstreamer5_media_core dvbstreamer5_jsoncpp)
add_test(NAME ticker_smoke COMMAND dvbstreamer5_ticker_test)

add_executable(dvbstreamer5_hardware_ci_test tests/test_hardware_ci_v679.cpp)
target_include_directories(dvbstreamer5_hardware_ci_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(dvbstreamer5_hardware_ci_test PRIVATE dvbstreamer5_jsoncpp)
add_test(NAME hardware_ci_v679 COMMAND dvbstreamer5_hardware_ci_test)

add_executable(dvbstreamer5_hardware_ci_transport_test tests/test_hardware_ci_transport_v680.cpp)
target_include_directories(dvbstreamer5_hardware_ci_transport_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
add_test(NAME hardware_ci_transport_v680 COMMAND dvbstreamer5_hardware_ci_transport_test)

add_executable(dvbstreamer5_hardware_ci_session_test tests/test_hardware_ci_session_v681.cpp)
target_include_directories(dvbstreamer5_hardware_ci_session_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
add_test(NAME hardware_ci_session_v681 COMMAND dvbstreamer5_hardware_ci_session_test)

add_executable(dvbstreamer5_hardware_ci_service_test tests/test_hardware_ci_service_v682.cpp)
target_include_directories(dvbstreamer5_hardware_ci_service_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(dvbstreamer5_hardware_ci_service_test PRIVATE dvbstreamer5_jsoncpp)
add_test(NAME hardware_ci_service_v682 COMMAND dvbstreamer5_hardware_ci_service_test)
add_executable(dvbstreamer5_hardware_ci_stream_test tests/test_hardware_ci_stream_v683.cpp)
target_include_directories(dvbstreamer5_hardware_ci_stream_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(dvbstreamer5_hardware_ci_stream_test PRIVATE dvbstreamer5_jsoncpp Threads::Threads)
add_test(NAME hardware_ci_stream_v683 COMMAND dvbstreamer5_hardware_ci_stream_test)
add_executable(dvbstreamer5_hw_mmi_test tests/test_hardware_ci_mmi_v700_1.cpp)
target_include_directories(dvbstreamer5_hw_mmi_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(dvbstreamer5_hw_mmi_test PRIVATE dvbstreamer5_jsoncpp Threads::Threads)
add_test(NAME hardware_ci_mmi_v700_1 COMMAND dvbstreamer5_hw_mmi_test)
set_tests_properties(hardware_ci_mmi_v700_1 PROPERTIES TIMEOUT 20)
add_executable(dvbstreamer5_hardware_ci_multi_test tests/test_hardware_ci_multi_v684.cpp)
target_include_directories(dvbstreamer5_hardware_ci_multi_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(dvbstreamer5_hardware_ci_multi_test PRIVATE dvbstreamer5_jsoncpp Threads::Threads)
add_test(NAME hardware_ci_multi_v684 COMMAND dvbstreamer5_hardware_ci_multi_test)
add_executable(dvbstreamer5_hardware_ci_slot_test tests/test_hardware_ci_slot_v684_1.cpp)
target_include_directories(dvbstreamer5_hardware_ci_slot_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(dvbstreamer5_hardware_ci_slot_test PRIVATE dvbstreamer5_jsoncpp Threads::Threads)
add_test(NAME hardware_ci_slot_v684_1 COMMAND dvbstreamer5_hardware_ci_slot_test)
add_executable(dvbstreamer5_hardware_ci_stress_test tests/test_hardware_ci_stress_v694_1.cpp)
target_include_directories(dvbstreamer5_hardware_ci_stress_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(dvbstreamer5_hardware_ci_stress_test PRIVATE dvbstreamer5_jsoncpp Threads::Threads)
add_test(NAME hardware_ci_stress_v694_1 COMMAND dvbstreamer5_hardware_ci_stress_test)
set_tests_properties(hardware_ci_stress_v694_1 PROPERTIES TIMEOUT 30)

add_executable(dvbstreamer5_input_diag_test tests/test_input_stage_diagnostic_v644.cpp)
target_include_directories(dvbstreamer5_input_diag_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
add_test(NAME input_stage_diagnostic_v644 COMMAND dvbstreamer5_input_diag_test)

add_executable(dvbstreamer5_cw_generation_test tests/test_cw_generation_boundary_v645.cpp)
target_include_directories(dvbstreamer5_cw_generation_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
add_test(NAME cw_generation_boundary_v645 COMMAND dvbstreamer5_cw_generation_test)

add_executable(dvbstreamer5_async_hls_input_test tests/test_async_hls_input_v649.cpp)
target_include_directories(dvbstreamer5_async_hls_input_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(dvbstreamer5_async_hls_input_test PRIVATE Threads::Threads)
add_test(NAME async_hls_input_v649 COMMAND dvbstreamer5_async_hls_input_test)

add_executable(dvbstreamer5_observer_clock_test tests/test_observer_clock_recovery_v648.cpp)
target_include_directories(dvbstreamer5_observer_clock_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
add_test(NAME observer_clock_recovery_v648 COMMAND dvbstreamer5_observer_clock_test)

add_executable(dvbstreamer5_warning_gate_test tests/test_steady_warning_gate_v647.cpp)
target_include_directories(dvbstreamer5_warning_gate_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
add_test(NAME steady_warning_gate_v647 COMMAND dvbstreamer5_warning_gate_test)

add_executable(dvbstreamer5_ordinary_reply_test tests/test_ordinary_reply_v646.cpp)
target_include_directories(dvbstreamer5_ordinary_reply_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
add_test(NAME ordinary_reply_v646 COMMAND dvbstreamer5_ordinary_reply_test)

# V642: exercise the actual manager using an opaque synthetic TS plugin.
add_library(dvbstreamer5_ca_parallel_test_plugin SHARED tests/ca_parallel_test_plugin.cpp)
target_include_directories(dvbstreamer5_ca_parallel_test_plugin PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(dvbstreamer5_ca_parallel_test_plugin PRIVATE pthread)
set_target_properties(dvbstreamer5_ca_parallel_test_plugin PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/ca-test-plugins")
add_executable(dvbstreamer5_ca_parallel_test tests/test_ca_parallel.cpp src/CaBackend.cpp)
target_include_directories(dvbstreamer5_ca_parallel_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(dvbstreamer5_ca_parallel_test PRIVATE
    dvbstreamer5_jsoncpp dvbstreamer5_boost_headers pthread dl)
add_dependencies(dvbstreamer5_ca_parallel_test dvbstreamer5_ca_parallel_test_plugin)
add_test(NAME ca_parallel_sessions COMMAND dvbstreamer5_ca_parallel_test
    $<TARGET_FILE:dvbstreamer5_ca_parallel_test_plugin>)
set_tests_properties(ca_parallel_sessions PROPERTIES TIMEOUT 45)

add_executable(DVBStreamer5
    src/main.cpp
    src/utils.cpp
    src/ConfigManager.cpp
    src/ExternalXmltv.cpp
    src/EpgDiskCache.cpp
    src/DvbEitOutput.cpp
    src/EpgUdpOutput.cpp
    src/DvbSubtitlePassthrough.cpp
    src/DvbSatellite.cpp
    src/CardManager.cpp
    src/CaBackend.cpp
    src/TelegramNotifier.cpp
    src/StableUdpOutput.cpp
    src/mpts/MptsOutputManager.cpp
    src/StreamManager.cpp
    src/TranscoderModule.cpp
    src/protocols/stream/inputs/StreamVdrInputProtocol.cpp
    src/HttpServer.cpp
    ${EMBEDDED_WEB_ASSET_SOURCE}
    src/OscamMiniManager.cpp
)

# Build BISS-1 and BISS2 plugins with the application.
add_dependencies(DVBStreamer5 dvbstreamer5_ca_biss dvbstreamer5_ca_biss2)

target_link_libraries(DVBStreamer5
    dvbstreamer5_boost_headers
    dvbstreamer5_media_core
    dvbstreamer5_jsoncpp
    dvbstreamer5_dvbcsa
    OpenSSL::Crypto
    pthread
    dl
)
# Newcamd is mandatory runtime content; building DVBStreamer5 also builds the plugin.
# XMLTV HTTP fetch/XML parser and gzip support. The media core itself has
# no dependency on these libraries; they link only to the control executable.
find_package(ZLIB REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBCURL REQUIRED IMPORTED_TARGET libcurl)
find_package(LibXml2 REQUIRED)
# DOCX ticker import tests: no file uploads or network needed.
add_executable(dvbstreamer5_docx_import_test
    tests/ticker/test_docx_import.cpp)
target_include_directories(dvbstreamer5_docx_import_test PRIVATE
    ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(dvbstreamer5_docx_import_test PRIVATE
    LibXml2::LibXml2 ZLIB::ZLIB)
add_test(NAME ticker_docx_import COMMAND dvbstreamer5_docx_import_test)

add_executable(dvbstreamer5_source_pcr_config_test
    tests/test_dvb_source_pcr_config.cpp src/ConfigManager.cpp src/utils.cpp)
target_link_libraries(dvbstreamer5_source_pcr_config_test PRIVATE
    dvbstreamer5_boost_headers dvbstreamer5_media_core
    dvbstreamer5_jsoncpp OpenSSL::Crypto)
add_test(NAME dvb_source_pcr_config COMMAND dvbstreamer5_source_pcr_config_test)

# V514: pure policy test, no VAAPI/GPU required.
add_executable(dvbstreamer5_vaapi_hrd_policy_test tests/media_core/test_vaapi_hrd_policy.cpp)
target_include_directories(dvbstreamer5_vaapi_hrd_policy_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
add_test(NAME vaapi_hrd_policy COMMAND dvbstreamer5_vaapi_hrd_policy_test)

# V516: WISI encoder profile is off by default and isolated per tile.
# Validate backend-independent buffer arithmetic without GPU hardware.
add_executable(dvbstreamer5_wisi_profile_policy_test
    tests/media_core/test_wisi_chameleon_profile_policy.cpp)
target_include_directories(dvbstreamer5_wisi_profile_policy_test PRIVATE
    ${CMAKE_SOURCE_DIR}/src)
add_test(NAME wisi_profile_policy COMMAND dvbstreamer5_wisi_profile_policy_test)

# Saved per-stream JSON flag must round-trip and never change legacy streams.
add_executable(dvbstreamer5_wisi_profile_config_test
    tests/test_wisi_chameleon_profile_config.cpp
    src/ConfigManager.cpp src/utils.cpp)
target_link_libraries(dvbstreamer5_wisi_profile_config_test PRIVATE
    dvbstreamer5_boost_headers dvbstreamer5_media_core
    dvbstreamer5_jsoncpp OpenSSL::Crypto)
add_test(NAME wisi_profile_config COMMAND dvbstreamer5_wisi_profile_config_test)


# V384: fail-closed Cesbo middleware auth, HLS token propagation and SRT token
# parsing. The test uses no network, decoders, tuners or live service.
add_executable(dvbstreamer5_stream_auth_test tests/test_stream_auth_backend.cpp)
target_include_directories(dvbstreamer5_stream_auth_test PRIVATE
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/third_party)
target_link_libraries(dvbstreamer5_stream_auth_test PRIVATE
    dvbstreamer5_http_client dvbstreamer5_jsoncpp)
add_test(NAME stream_auth_backend COMMAND dvbstreamer5_stream_auth_test)

add_executable(dvbstreamer5_udp_vbr_pcr_test tests/test_udp_vbr_pcr_clock.cpp)
target_include_directories(dvbstreamer5_udp_vbr_pcr_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
add_test(NAME udp_vbr_pcr_clock COMMAND dvbstreamer5_udp_vbr_pcr_test)

# V518: automatic transcoded UDP-VBR burst cap and PCR deadline safety.
add_executable(dvbstreamer5_vbr_peak_rate_test
    tests/test_vbr_peak_rate_policy.cpp)
target_include_directories(dvbstreamer5_vbr_peak_rate_test PRIVATE
    ${CMAKE_SOURCE_DIR}/src)
add_test(NAME udp_vbr_peak_rate COMMAND dvbstreamer5_vbr_peak_rate_test)

add_executable(dvbstreamer5_shared_vbr_test tests/test_shared_vbr_fanout.cpp)
target_include_directories(dvbstreamer5_shared_vbr_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(dvbstreamer5_shared_vbr_test PRIVATE
    dvbstreamer5_media_core Threads::Threads)
add_test(NAME shared_vbr_fanout COMMAND dvbstreamer5_shared_vbr_test)

add_executable(dvbstreamer5_hls_cache_test tests/test_hls_file_cache.cpp)
target_include_directories(dvbstreamer5_hls_cache_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
add_test(NAME hls_bounded_file_cache COMMAND dvbstreamer5_hls_cache_test)

add_executable(dvbstreamer5_http_epoll_test tests/test_http_ts_epoll.cpp)
target_include_directories(dvbstreamer5_http_epoll_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(dvbstreamer5_http_epoll_test PRIVATE Threads::Threads)
add_test(NAME http_ts_shared_epoll COMMAND dvbstreamer5_http_epoll_test)

add_executable(dvbstreamer5_stream_api_key_test tests/test_stream_auth_api_key.cpp)
target_include_directories(dvbstreamer5_stream_api_key_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(dvbstreamer5_stream_api_key_test PRIVATE
    OpenSSL::Crypto dvbstreamer5_boost_headers)
add_test(NAME stream_api_key_scope COMMAND dvbstreamer5_stream_api_key_test)

target_compile_definitions(DVBStreamer5 PRIVATE DVBSTREAMER5_HAVE_EPG_ZLIB=1)
target_link_libraries(DVBStreamer5 ZLIB::ZLIB PkgConfig::LIBCURL LibXml2::LibXml2)
message(STATUS "XMLTV external download: libcurl, libxml2 and gzip enabled")

add_dependencies(DVBStreamer5 dvbstreamer5_ca_newcamd)

option(DVBSTREAMER5_BUILD_MEDIA_CORE_TESTS "Build standalone native MPEG-TS/RTP tests" OFF)

# V494: the offline downscale benchmark must be buildable from a normal
# production CMake configure (MEDIA_CORE_TESTS defaults to OFF). Do not
# include it in normal production builds, unless tests were explicitly
# enabled. It never gets installed or packed in the portable bundle.
if(DVBSTREAMER5_BUILD_MEDIA_CORE_TESTS)
    add_executable(dvbstreamer5_downscale_benchmark
        tests/native_transcoder/benchmark_downscale.cpp)
else()
    add_executable(dvbstreamer5_downscale_benchmark EXCLUDE_FROM_ALL
        tests/native_transcoder/benchmark_downscale.cpp)
endif()
target_include_directories(dvbstreamer5_downscale_benchmark PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(dvbstreamer5_downscale_benchmark PRIVATE
    dvbstreamer5_media_core Threads::Threads dl)

# Always check the standalone benchmark driver's Python syntax.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    add_test(NAME downscale_benchmark_python_syntax
        COMMAND "${Python3_EXECUTABLE}" -m py_compile
                "${CMAKE_SOURCE_DIR}/scripts/benchmark_downscale.py")
endif()

if(DVBSTREAMER5_BUILD_MEDIA_CORE_TESTS)
    add_subdirectory(tests/media_core)
    add_subdirectory(tests/native_hls)
    add_subdirectory(tests/native_srt)
    add_subdirectory(tests/native_protocols)
    add_subdirectory(tests/native_transcoder)
endif()

option(DVBSTREAMER5_BUILD_MP2_ENCODER_TESTS "Build standalone PCM-to-MP2 encoder tests" OFF)
if(DVBSTREAMER5_BUILD_MP2_ENCODER_TESTS)
    add_subdirectory(tests/mp2_encoder)
endif()

option(DVBSTREAMER5_BUILD_VENDOR_TESTS "Build tests for vendored third-party libraries" OFF)
if(DVBSTREAMER5_BUILD_VENDOR_TESTS)
    add_subdirectory(tests/vendor)
    add_subdirectory(tests/http_client)
    add_subdirectory(tests/boost_headers)
endif()

option(DVBSTREAMER5_BUILD_CA_PLUGIN_EXAMPLE "Build non-decoding CaBackend ABI example plugin" OFF)
if(DVBSTREAMER5_BUILD_CA_PLUGIN_EXAMPLE)
    add_library(dvbstreamer5_ca_passthrough_example SHARED
        examples/ca_backend_passthrough_plugin.cpp
    )
    target_include_directories(dvbstreamer5_ca_passthrough_example PRIVATE
        ${CMAKE_SOURCE_DIR}/src
    )
    set_target_properties(dvbstreamer5_ca_passthrough_example PROPERTIES
        PREFIX ""
        OUTPUT_NAME "dvbstreamer5-ca-passthrough-example"
    )
endif()

install(TARGETS DVBStreamer5 RUNTIME DESTINATION bin)
install(TARGETS dvbstreamer5_ca_newcamd LIBRARY DESTINATION ca-plugins)

include(${CMAKE_SOURCE_DIR}/cmake/OscamMini.cmake)

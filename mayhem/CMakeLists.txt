# Mayhem harness build: compiles the TTKMusicPlayer sources that parse untrusted input (playlist
# readers, lyric decoders, DLNA device XML, the embedded HTTP server) plus the qmmp core
# (upstream's `plugins` branch at a pinned commit, fetched by the Dockerfile into QMMP_DIR, since master
# ships only its headers).
# TTK_FUZZ=ON builds the libFuzzer + standalone harnesses; TTK_FUZZ=OFF builds the selftest oracle.
cmake_minimum_required(VERSION 3.16)
project(ttkfuzz CXX C)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_AUTOMOC ON)
option(TTK_FUZZ "build fuzz harnesses" ON)
set(FUZZ_ENGINE "-fsanitize=fuzzer" CACHE STRING "libFuzzer link flag")
set(STANDALONE_MAIN "" CACHE FILEPATH "run-once driver")
set(FUZZ_LINK_EXTRA "" CACHE STRING "flags for every fuzz/standalone link")
set(LSAN_OFF "" CACHE FILEPATH "TU that turns LeakSanitizer off (mayhem/lsan_off.cc)")
set(QMMP_DIR "/opt/toolchains/deps/qmmp-69d9ddd/src/qmmp" CACHE PATH "qmmp tree of upstream's plugins branch")

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Xml Network)
find_package(PkgConfig REQUIRED)
pkg_check_modules(TAG REQUIRED taglib)

get_filename_component(U ${CMAKE_CURRENT_SOURCE_DIR}/.. ABSOLUTE)
set(H ${CMAKE_CURRENT_SOURCE_DIR}/harnesses)
set(Q ${QMMP_DIR}/src/qmmp)
set(P ${U}/TTKModule/TTKCore)
set(L ${U}/TTKCommon/TTKLibrary)
set(X ${U}/TTKThirdParty/TTKExtras)

file(GLOB QMMP_SRC ${Q}/*.cpp ${Q}/*.h ${Q}/equ/*.c ${Q}/equ/*.h)
add_library(qmmpcore STATIC ${QMMP_SRC})
target_compile_definitions(qmmpcore PUBLIC QMMP_LIBRARY)
target_include_directories(qmmpcore PUBLIC ${Q} ${QMMP_DIR}/src ${TAG_INCLUDE_DIRS})
target_link_libraries(qmmpcore PUBLIC Qt6::Core Qt6::Gui Qt6::Widgets ${TAG_LIBRARIES})

file(GLOB PL ${P}/musicPlaylistKits/*.cpp)
add_library(ttkcore STATIC ${PL}
  ${P}/musicLrcKits/musiclrcparser.cpp
  ${P}/musicCoreKits/musicsong.cpp ${P}/musicCoreKits/musicsonghelper.cpp
  ${P}/musicCoreKits/musicsongmeta.cpp ${P}/musicCoreKits/musicformats.cpp
  ${P}/musicCoreKits/musicsettingmanager.h
  ${L}/ttkabstractxml.cpp ${L}/ttktime.cpp ${L}/ttkregularexpression.cpp
  ${P}/musicUtilsKits/musicstringutils.cpp ${P}/musicUtilsKits/musicnumberutils.cpp
  ${X}/qdlna/qdlnaxml.cpp
  ${L}/ttkcryptographichash.cpp ${P}/musicUtilsKits/musicalgorithmutils.cpp
  ${X}/qalgorithm/aeswrapper.cpp ${X}/qalgorithm/deswrapper.cpp ${X}/qalgorithm/aes_cbc.cpp
  ${X}/qalgorithm/aes_core.cpp ${X}/qalgorithm/aes_ecb.cpp ${X}/qalgorithm/cbc128.cpp
  ${H}/stubs.cpp)
foreach(d ${U}/TTKCommon ${U}/TTKCommon/base ${L} ${P}/musicCoreKits ${P}/musicPlaylistKits
          ${P}/musicUtilsKits ${P}/musicLrcKits ${U}/TTKThirdParty/TTKqmmp ${U}/TTKThirdParty/Zlib
          ${X} ${X}/qdlna ${X}/qhttpserver ${X}/qalgorithm ${U}/TTKThirdParty ${U}/TTKConfig)
  target_include_directories(ttkcore PUBLIC ${d})
endforeach()
target_compile_definitions(ttkcore PUBLIC TTK_LIBRARY)
target_link_libraries(ttkcore PUBLIC qmmpcore Qt6::Xml Qt6::Network z)

set(N ${P}/musicNetworkKits)
add_library(ttknet STATIC
  ${N}/core/musicabstractnetwork.cpp ${N}/core/musicpagequeryrequest.cpp ${N}/core/musicabstractqueryrequest.cpp
  ${N}/music/core/musicquerysongrequest.cpp
  ${N}/music/wy/musicwyqueryinterface.cpp ${N}/music/wy/musicwyquerysongrequest.cpp
  ${N}/music/zed/musicunityqueryinterface.cpp ${P}/musicUtilsKits/musicurlutils.cpp
  ${P}/musicCoreKits/musicbackgroundconfigmanager.cpp ${P}/musicSearchKits/musicsongsearchrecordconfigmanager.cpp
  ${P}/musicToolsKits/musicdownloadrecordconfigmanager.cpp ${N}/radio/fm/musicfmconfigmanager.cpp
  ${L}/ttkabstractnetwork.cpp ${L}/ttkeventloop.cpp ${U}/TTKCommon/TTKLibrary/ttkplatformsystem.cpp)
target_include_directories(ttknet PUBLIC ${N} ${N}/core ${N}/tools ${N}/music ${N}/music/core ${N}/music/wy ${N}/music/zed ${N}/radio/fm ${P}/musicSearchKits ${P}/musicToolsKits)
target_link_libraries(ttknet PUBLIC ttkcore)

set(Z ${U}/TTKThirdParty/Zlib/ttkzip)
add_library(ttkskin STATIC
  ${P}/musicCoreKits/musicextractmanager.cpp ${P}/musicUtilsKits/musicimageutils.cpp
  ${Z}/unzip.c ${Z}/zip.c ${Z}/ioapi.c)
target_include_directories(ttkskin PUBLIC ${U}/TTKThirdParty/Zlib ${Z})
target_link_libraries(ttkskin PUBLIC ttkcore)

add_library(httpparser STATIC ${X}/qhttpserver/http_parser.c)
target_include_directories(httpparser PUBLIC ${X}/qhttpserver)

# The embedded HTTP server the DLNA file server runs (QHttpConnection + its request/response objects,
# QHttpServer for the status-code table, QDlnaFileServer::handleRequest): fuzz_http_parser's target.
add_library(ttkhttp STATIC
  ${X}/qhttpserver/qhttpconnection.cpp ${X}/qhttpserver/qhttpconnection.h
  ${X}/qhttpserver/qhttprequest.cpp ${X}/qhttpserver/qhttprequest.h
  ${X}/qhttpserver/qhttpresponse.cpp ${X}/qhttpserver/qhttpresponse.h
  ${X}/qhttpserver/qhttpserver.cpp ${X}/qhttpserver/qhttpserver.h
  ${X}/qdlna/qdlnafileserver.cpp ${X}/qdlna/qdlnafileserver.h)
target_link_libraries(ttkhttp PUBLIC ttkcore httpparser)

if(TTK_FUZZ)
  separate_arguments(FUZZ_ENGINE_L UNIX_COMMAND "${FUZZ_ENGINE}")
  separate_arguments(FUZZ_LINK_EXTRA_L UNIX_COMMAND "${FUZZ_LINK_EXTRA}")
  foreach(t fuzz_playlist fuzz_lrc fuzz_cue fuzz_dlna_xml fuzz_http_parser fuzz_crypto fuzz_wy_query fuzz_config_xml fuzz_skin)
    foreach(v "" "-standalone")
      if(v STREQUAL "")
        add_executable(${t}${v} ${H}/${t}.cpp ${LSAN_OFF})
        target_link_options(${t}${v} PRIVATE ${FUZZ_ENGINE_L} ${FUZZ_LINK_EXTRA_L})
      else()
        add_executable(${t}${v} ${H}/${t}.cpp ${LSAN_OFF} ${STANDALONE_MAIN})
        target_link_options(${t}${v} PRIVATE ${FUZZ_LINK_EXTRA_L})
      endif()
      target_link_libraries(${t}${v} PRIVATE ttkskin ttknet ttkhttp ttkcore httpparser)
    endforeach()
  endforeach()
else()
  add_executable(ttk_selftest ${H}/ttk_selftest.cpp)
  target_link_libraries(ttk_selftest PRIVATE ttkcore httpparser)
endif()

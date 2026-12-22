cmake_minimum_required(VERSION 3.18)
project(compuserve_decomp VERSION 3.0.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Debug, Release, RelWithDebInfo or MinSizeRel" FORCE)
endif()

set(CIS_CORE_SOURCES
    src/core/cis_crypto.cpp
    src/core/cis_sixbit.cpp
    src/core/cis_bplus.cpp
    src/core/cis_hmi.cpp
    src/core/cis_link.cpp
    src/core/cis_mail.cpp
    src/core/cis_start.cpp
    src/core/cis_graphics.cpp
    src/core/cis_cabinet.cpp
    src/net/cis_client.cpp
    src/net/cis_password.cpp
    src/net/cis_server.cpp
    src/net/cis_store.cpp
    src/net/hmi_channel.cpp
    src/net/stream.cpp
)

add_library(cis_core STATIC ${CIS_CORE_SOURCES})
target_include_directories(cis_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
if(WIN32)
    target_link_libraries(cis_core PUBLIC ws2_32)
else()
    find_package(Threads REQUIRED)
    target_link_libraries(cis_core PUBLIC Threads::Threads)
endif()

if(WIN32)
    set(CIS_WIN32_LINK_FLAGS "")
    if(MINGW)
        set(CIS_WIN32_LINK_FLAGS "-static-libgcc" "-static-libstdc++" "-Wl,-Bstatic" "-lwinpthread" "-Wl,-Bdynamic")
    endif()

    # Small helpers, recreated from the code of the originals
    add_executable(gocserve WIN32 src/gocserve/gocserve.cpp)
    target_include_directories(gocserve PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_link_options(gocserve PRIVATE ${CIS_WIN32_LINK_FLAGS})

    add_executable(cs WIN32 src/cs2000_stub/cs.cpp)
    target_include_directories(cs PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_link_options(cs PRIVATE ${CIS_WIN32_LINK_FLAGS})

    add_executable(k WIN32 src/k_util/k.cpp)
    target_link_libraries(k PRIVATE advapi32)
    target_link_options(k PRIVATE ${CIS_WIN32_LINK_FLAGS})

    # Libraries with the export tables of the originals. docs/DECOMP_STATUS.md says what is behind them.
    foreach(dll_spec
        "gtbn240c;src/dlls/gtbn240c.cpp;src/dlls/gtbn240c.def"
        "fcfold32;src/dlls/fcfold32.cpp;src/dlls/fcfold32.def"
        "csiras;src/dlls/csiras.cpp;src/dlls/csiras.def"
        "csmedia2;src/dlls/csmedia2.cpp;src/dlls/csmedia2.def"
        "raschk32;src/dlls/raschk32.cpp;src/dlls/raschk32.def"
        "smmccta;src/dlls/smmccta.cpp;src/dlls/smmccta.def"
        "csddial;src/dlls/csddial.cpp;src/dlls/csddial.def"
        "sysres;src/dlls/sysres.cpp;src/dlls/sysres.def"
        "iwengx32;src/dlls/iwengx32.cpp;src/dlls/iwengx32.def"
        "dragman;src/dlls/dragman.cpp;src/dlls/dragman.def"
    )
        list(GET dll_spec 0 _tname)
        list(GET dll_spec 1 _tsrc)
        list(GET dll_spec 2 _tdef)
        add_library(${_tname} SHARED ${_tsrc} ${_tdef})
        set_target_properties(${_tname} PROPERTIES PREFIX "")
        target_link_libraries(${_tname} PRIVATE cis_core)
        if(MINGW)
            target_link_options(${_tname} PRIVATE "-Wl,--enable-stdcall-fixup" ${CIS_WIN32_LINK_FLAGS})
        endif()
    endforeach()

    # The five service plug-ins of CompuServe 3.0.1 (@1 Register)
    foreach(plug_spec
        "formcb;1"
        "news;2"
        "termin;3"
        "dlgpp;4"
        "generl;5"
    )
        list(GET plug_spec 0 _pname)
        list(GET plug_spec 1 _pkind)
        add_library(${_pname} SHARED src/dlls/cs3_plugin.cpp src/dlls/cs3_plugin.def)
        set_target_properties(${_pname} PROPERTIES PREFIX "")
        target_compile_definitions(${_pname} PRIVATE CS3_PLUGIN_KIND=${_pkind})
        if(MINGW)
            target_link_options(${_pname} PRIVATE ${CIS_WIN32_LINK_FLAGS})
        endif()
    endforeach()

    # The desktops
    foreach(era_spec
        "vidtex;1985"
        "wincim;1995"
        "cs3;1996"
    )
        list(GET era_spec 0 _ename)
        list(GET era_spec 1 _eyear)
        add_executable(${_ename} WIN32 src/client/multi_era_ui.cpp)
        target_compile_definitions(${_ename} PRIVATE CIS_TARGET_ERA=${_eyear})
        target_link_libraries(${_ename} PRIVATE cis_core ws2_32 comctl32 user32 gdi32)
        target_link_libraries(${_ename} PRIVATE bcrypt comdlg32 advapi32)
        target_link_options(${_ename} PRIVATE ${CIS_WIN32_LINK_FLAGS})
    endforeach()

    set(WINCIM_DIALOGS src/client/wincim_services.rc src/client/wincim_mail.rc src/client/wincim_preferences.rc src/client/wincim_news.rc src/client/wincim_session.rc)
    target_sources(wincim PRIVATE ${WINCIM_DIALOGS})

    add_executable(wcs2000 WIN32 src/client/multi_era_ui.cpp)
    target_compile_definitions(wcs2000 PRIVATE CIS_TARGET_ERA=1999)
    target_link_libraries(wcs2000 PRIVATE cis_core ws2_32 comctl32 user32 gdi32 bcrypt comdlg32 advapi32)
    set_target_properties(wcs2000 PROPERTIES ENABLE_EXPORTS ON)
    if(MINGW)
        target_link_options(wcs2000 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/client/wcs2000.def" "-Wl,--enable-stdcall-fixup" ${CIS_WIN32_LINK_FLAGS})
    else()
        target_sources(wcs2000 PRIVATE src/client/wcs2000.def)
    endif()
else()
    enable_testing()

    add_executable(test_cis_core tests/test_cis_core.cpp)
    target_link_libraries(test_cis_core PRIVATE cis_core)
    add_test(NAME test_cis_core COMMAND test_cis_core)

    add_executable(test_wire tests/test_wire.cpp)
    target_link_libraries(test_wire PRIVATE cis_core)
    add_test(NAME test_wire COMMAND test_wire)

    add_executable(test_cis_loopback tests/test_cis_loopback.cpp)
    target_link_libraries(test_cis_loopback PRIVATE cis_core)
    add_test(NAME test_cis_loopback COMMAND test_cis_loopback)

    add_executable(test_service_catalog tests/test_service_catalog.cpp)
    add_test(NAME test_service_catalog COMMAND test_service_catalog)
endif()

# The host and its command line client, for every system
add_executable(cis_server src/server/cis_server_main.cpp)
target_link_libraries(cis_server PRIVATE cis_core)
add_executable(cis_cli src/cli/cis_cli.cpp)
target_link_libraries(cis_cli PRIVATE cis_core)
if(MINGW)
    target_link_options(cis_server PRIVATE -static)
    target_link_options(cis_cli PRIVATE -static)
endif()

# Optional interactive regression fixture. No original media required.
if(WIN32)
    add_executable(test_wincim_preferences EXCLUDE_FROM_ALL tests/test_wincim_preferences.cpp ${WINCIM_DIALOGS})
    target_include_directories(test_wincim_preferences PRIVATE src/client)
    target_link_libraries(test_wincim_preferences PRIVATE user32 gdi32 advapi32)
    add_executable(test_wincim_mail EXCLUDE_FROM_ALL tests/test_wincim_mail.cpp src/client/wincim_mail.rc)
    target_include_directories(test_wincim_mail PRIVATE src/client include)
    target_link_libraries(test_wincim_mail PRIVATE cis_core user32 comdlg32)
    add_executable(live_wincim EXCLUDE_FROM_ALL tools/live_wincim.cpp)
    target_link_libraries(live_wincim PRIVATE cis_core ws2_32 comctl32 user32 advapi32)
    add_executable(test_art_setup EXCLUDE_FROM_ALL tests/test_art_setup.cpp)
    target_include_directories(test_art_setup PRIVATE src/client)
    target_link_libraries(test_art_setup PRIVATE user32 comdlg32 advapi32)
    if(MINGW)
        target_link_options(test_wincim_preferences PRIVATE -static)
        target_link_options(test_wincim_mail PRIVATE -static)
        target_link_options(live_wincim PRIVATE -static)
        # This per-user dialog fixture needs no installer privileges.
        target_sources(test_art_setup PRIVATE tests/test_art_setup.rc)
        target_include_directories(test_art_setup PRIVATE tests)
        target_link_options(test_art_setup PRIVATE -static)
    endif()
    # What tools/check_desktop.sh runs
    add_custom_target(desktop_tests DEPENDS test_wincim_preferences test_wincim_mail test_art_setup live_wincim)
endif()

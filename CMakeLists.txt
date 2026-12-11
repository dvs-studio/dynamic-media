cmake_minimum_required(VERSION 3.21)

project(DynamicMedia VERSION 1.0.0 LANGUAGES C)

# Enforce strict C17 compilation with zero C++ fallback
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

include(CTest)

# Dependency discovery via vcpkg toolchain
find_package(FFMPEG REQUIRED)
find_package(WebP CONFIG REQUIRED)
find_package(GIF REQUIRED)
find_package(PNG REQUIRED)
find_package(unofficial-sqlite3 CONFIG REQUIRED)
find_package(assimp CONFIG REQUIRED)

# Shared core library (C17)
add_library(dm_core STATIC
    native/src/dm_paths.c
    native/src/dm_settings.c
    native/src/dm_navigation.c
    native/src/dm_quicklook.c
    native/src/dm_integrations.c
    native/src/dm_preview_scheduler.c
    native/src/dm_ui_layout.c
    native/src/dm_resampler.c
    native/src/dm_theme.c
    native/src/dm_icons.c
    native/src/dm_splash.c
    native/src/dm_still_preview.c
    native/src/dm_audio_preview.c
    native/src/dm_dragdrop.c
    native/src/dm_drag_source.c
    native/src/dm_shell_actions.c
    native/src/dm_shell_thumbs.c
    native/src/dm_video_cache.c
    native/src/dm_model_anim.c
    native/src/dm_model_thumb.c
    native/src/dm_bone_presenter.c
    native/src/dm_seq_export.c
    native/src/dm_gallery_input.c
    native/src/dm_db.c
    native/src/dm_decoder.c
    native/src/dm_watcher.c
    native/src/dm_shell.c
    native/src/dm_dialogs.c
    third_party/ufbx/ufbx.c
)

target_compile_features(dm_core PUBLIC c_std_17)
target_include_directories(dm_core
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/native/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/third_party/cgltf"
        "${CMAKE_CURRENT_SOURCE_DIR}/third_party/ufbx"
        ${FFMPEG_INCLUDE_DIRS}
)

target_link_libraries(dm_core
    PUBLIC
        ${FFMPEG_LIBRARIES}
        WebP::webp
        WebP::webpdemux
        GIF::GIF
        PNG::PNG
        unofficial::sqlite3::sqlite3
        assimp::assimp
)

target_compile_definitions(dm_core PUBLIC DM_HAS_ASSIMP=1)

if(WIN32)
    target_link_libraries(dm_core
        PUBLIC
            user32
            gdi32
            comctl32
            comdlg32
            shell32
            ole32
            advapi32
            dwmapi
            uxtheme
            avrt
            uuid
    )
    target_compile_definitions(dm_core
        PUBLIC
            UNICODE
            _UNICODE
            _CRT_SECURE_NO_WARNINGS
    )
endif()

if(NOT WIN32)
    target_link_libraries(dm_core PUBLIC m)
endif()

if(MSVC)
    target_compile_options(dm_core PRIVATE $<$<COMPILE_LANGUAGE:C>:/W4 /utf-8 /std:c17>)
    set_source_files_properties(third_party/ufbx/ufbx.c PROPERTIES COMPILE_OPTIONS "/w;/std:c17")
else()
    target_compile_options(dm_core PRIVATE $<$<COMPILE_LANGUAGE:C>:-Wall -Wextra>)
    set_source_files_properties(third_party/ufbx/ufbx.c PROPERTIES COMPILE_OPTIONS "-w")
endif()

# Main Windows GUI executable target
if(WIN32)
    add_executable(DynamicMedia WIN32
        native/src/dm_main.c
        resources/dynamic_media.rc
        resources/app.manifest
    )
else()
    add_executable(DynamicMedia
        native/src/dm_main.c
    )
endif()

set_target_properties(DynamicMedia PROPERTIES
    OUTPUT_NAME "DynamicMedia"
    C_STANDARD 17
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF
)

target_link_libraries(DynamicMedia PRIVATE dm_core)

if(MSVC)
    target_compile_options(DynamicMedia PRIVATE $<$<COMPILE_LANGUAGE:C>:/W4 /utf-8 /std:c17>)
else()
    target_compile_options(DynamicMedia PRIVATE $<$<COMPILE_LANGUAGE:C>:-Wall -Wextra>)
endif()

# Optional Windows Explorer 3D .xpng COM Thumbnail Provider DLL (strict ISO C17)
if(WIN32)
    add_library(DynamicMediaThumbProvider SHARED
        native/src/dm_thumb_provider.c
        native/src/dm_thumb_provider.def
    )
    set_target_properties(DynamicMediaThumbProvider PROPERTIES
        OUTPUT_NAME "DynamicMediaThumbProvider"
        PREFIX ""
        C_STANDARD 17
        C_STANDARD_REQUIRED ON
        C_EXTENSIONS OFF
    )
    target_link_libraries(DynamicMediaThumbProvider PRIVATE
        PNG::PNG
        shlwapi
        ole32
        propsys
        uuid
    )
    target_compile_definitions(DynamicMediaThumbProvider PRIVATE
        UNICODE
        _UNICODE
        _CRT_SECURE_NO_WARNINGS
    )
    if(MSVC)
        target_compile_options(DynamicMediaThumbProvider PRIVATE $<$<COMPILE_LANGUAGE:C>:/W4 /utf-8 /std:c17>)
    else()
        target_compile_options(DynamicMediaThumbProvider PRIVATE $<$<COMPILE_LANGUAGE:C>:-Wall -Wextra>)
    endif()
endif()

# Automated CTest suite
if(BUILD_TESTING)
    add_executable(test_paths_and_formats tests/test_paths_and_formats.c)
    target_link_libraries(test_paths_and_formats PRIVATE dm_core)
    set_target_properties(test_paths_and_formats PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    add_test(NAME test_paths_and_formats COMMAND test_paths_and_formats)

    add_executable(test_navigation_quicklook
        tests/test_navigation_quicklook.c
        native/src/dm_paths.c
        native/src/dm_settings.c
        native/src/dm_navigation.c
        native/src/dm_quicklook.c
        native/src/dm_integrations.c
        native/src/dm_dragdrop.c
        native/src/dm_drag_source.c
        native/src/dm_shell_actions.c
    )
    target_include_directories(test_navigation_quicklook PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/native/include")
    set_target_properties(test_navigation_quicklook PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    if(WIN32)
        target_compile_definitions(test_navigation_quicklook PRIVATE UNICODE _UNICODE _CRT_SECURE_NO_WARNINGS)
        target_link_libraries(test_navigation_quicklook PRIVATE ole32 shell32 user32 uuid)
    endif()
    if(MSVC)
        target_compile_options(test_navigation_quicklook PRIVATE $<$<COMPILE_LANGUAGE:C>:/W4 /utf-8 /std:c17>)
    else()
        target_compile_options(test_navigation_quicklook PRIVATE $<$<COMPILE_LANGUAGE:C>:-Wall -Wextra>)
    endif()
    add_test(NAME test_navigation_quicklook COMMAND test_navigation_quicklook)

    add_executable(test_settings_and_layout
        tests/test_settings_and_layout.c
        native/src/dm_paths.c
        native/src/dm_settings.c
        native/src/dm_ui_layout.c
        native/src/dm_preview_scheduler.c
        native/src/dm_resampler.c
        native/src/dm_theme.c
        native/src/dm_icons.c
        native/src/dm_gallery_input.c
        native/src/dm_still_preview.c
    )
    target_include_directories(test_settings_and_layout PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/native/include")
    set_target_properties(test_settings_and_layout PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    if(WIN32)
        target_compile_definitions(test_settings_and_layout PRIVATE UNICODE _UNICODE _CRT_SECURE_NO_WARNINGS)
        target_link_libraries(test_settings_and_layout PRIVATE user32 gdi32 dwmapi)
    endif()
    if(MSVC)
        target_compile_options(test_settings_and_layout PRIVATE $<$<COMPILE_LANGUAGE:C>:/W4 /utf-8 /std:c17>)
    else()
        target_compile_options(test_settings_and_layout PRIVATE $<$<COMPILE_LANGUAGE:C>:-Wall -Wextra>)
    endif()
    add_test(NAME test_settings_and_layout COMMAND test_settings_and_layout)

    add_executable(test_db_and_xcache tests/test_db_and_xcache.c)
    target_link_libraries(test_db_and_xcache PRIVATE dm_core)
    set_target_properties(test_db_and_xcache PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    add_test(NAME test_db_and_xcache COMMAND test_db_and_xcache)

    add_executable(test_decoder_smoke tests/test_decoder_smoke.c)
    target_link_libraries(test_decoder_smoke PRIVATE dm_core)
    set_target_properties(test_decoder_smoke PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    add_test(NAME test_decoder_smoke COMMAND test_decoder_smoke)

    add_executable(test_model_geometry tests/test_model_geometry.c)
    target_link_libraries(test_model_geometry PRIVATE dm_core)
    set_target_properties(test_model_geometry PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    add_test(NAME test_model_geometry COMMAND test_model_geometry)
endif()

# Install rules for clean portable Windows x64 package
install(TARGETS DynamicMedia
    RUNTIME DESTINATION .
)
if(WIN32)
    install(TARGETS DynamicMediaThumbProvider
        RUNTIME DESTINATION .
    )
endif()

install(FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/defaults.ini"
    DESTINATION resources
)

install(DIRECTORY
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons"
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/branding"
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/viewer"
    DESTINATION resources
)

install(FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/docs/DESKTOP_REDESIGN_IMPLEMENTATION.md"
    "${CMAKE_CURRENT_SOURCE_DIR}/docs/SETTINGS_MENU_SPEC.md"
    "${CMAKE_CURRENT_SOURCE_DIR}/docs/VISUAL_REDESIGN_AND_LOOPING_PREVIEW_SPEC.md"
    "${CMAKE_CURRENT_SOURCE_DIR}/docs/WORKFLOW_UPDATE_REQUEST.md"
    "${CMAKE_CURRENT_SOURCE_DIR}/docs/GUI_RETOUCHING.md"
    "${CMAKE_CURRENT_SOURCE_DIR}/docs/AI_HANDOVER.md"
    "${CMAKE_CURRENT_SOURCE_DIR}/docs/BUILD_AND_RELEASE.md"
    "${CMAKE_CURRENT_SOURCE_DIR}/docs/DEPENDENCIES.md"
    "${CMAKE_CURRENT_SOURCE_DIR}/docs/AI_STUDIO_FTP_INTEGRATION_CONTRACT.md"
    DESTINATION docs
)

# Install Microsoft Visual C++ runtime libraries into package root
if(WIN32)
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION ".")
    include(InstallRequiredSystemLibraries)

    # Install third-party vcpkg Release DLLs (FFmpeg, libwebp, giflib, libpng, zlib, sqlite3)
    # without copying unrelated Windows system DLLs.
    if(DEFINED VCPKG_INSTALLED_DIR AND DEFINED VCPKG_TARGET_TRIPLET)
        set(DM_VCPKG_BIN_DIR "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/bin")
        install(CODE "
            file(GLOB _dm_dlls \"${DM_VCPKG_BIN_DIR}/*.dll\")
            if(_dm_dlls)
                file(INSTALL \${_dm_dlls} DESTINATION \"\${CMAKE_INSTALL_PREFIX}\")
            else()
                message(FATAL_ERROR \"No vcpkg runtime DLLs found in ${DM_VCPKG_BIN_DIR}\")
            endif()
        ")
    endif()
endif()

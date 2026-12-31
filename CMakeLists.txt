cmake_minimum_required(VERSION 3.16)
project(TapeSister VERSION 0.9.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

include(cmake/SunVox.cmake)

include(FetchContent)
FetchContent_Declare(
  miniaudio
  GIT_REPOSITORY https://github.com/mackron/miniaudio.git
  GIT_TAG 350784a9467a79d0fa65802132668e5afbcf3777
  GIT_SHALLOW FALSE
  SOURCE_SUBDIR _tapesister_header_only)
FetchContent_MakeAvailable(miniaudio)

add_library(tapesister_core src/ts_mandala.c src/ts_routing_matrix.c src/ts_matrix_effects.c src/ts_matrix_layout.c src/ts_source_route.c src/ts_clean_output.c src/ts_spatial.c src/ts_speakers.c src/ts_sample.c src/ts_prism.c src/ts_prism_performance.c src/ts_fm.c src/ts_audition.c src/ts_note_bank.c src/ts_keyboard_sequence.c
             src/ts_mosaic.c src/ts_pattern_card.c src/ts_note_event.c src/ts_midi_map.c src/ts_performance.c src/ts_audio_mixer.c
             src/ts_audio_lifecycle.c src/ts_performance_input.c
             src/ts_realtime_diagnostics.c src/ts_profile.c
             src/ts_sister_effects.c src/ts_sister_fallout.c src/ts_sister_post_fx.c src/ts_autopan.c src/ts_orbit.c
             src/ts_sister_limiter.c src/ts_compressor.c src/ts_transient.c src/ts_texture_fx.c src/ts_meta_fx.c src/ts_character_filter.c src/ts_ferrite.c src/ts_master_eq.c src/ts_eq_spectrum.c src/ts_router.c src/ts_router_performance.c src/ts_insert.c
             src/ts_sister_machine.c src/ts_dark_matter.c src/ts_sister_wave_snapshot.c
             src/ts_sister_runtime.c src/ts_sister_ui.c
             src/ts_sister_preset.c src/ts_sister_project_state.c
             src/ts_capture.c
             src/ts_capture_archive.c src/ts_performance_recorder.c
             src/ts_input_monitor.c
             src/ts_input_ownership.c
             src/ts_sample_pages.c src/ts_save_io.c
             src/ts_tile_id.c src/ts_sister_tracker.c src/ts_sister_tracker_project.c src/ts_tracker_embedded_codec.c src/ts_tracker_playback.c src/ts_tracker_edit.c
             src/ts_browser.c src/ts_config.c src/ts_audio_config.c
             src/ts_recipe.c src/ts_dsp_recipe.c
             src/ts_palette.c src/ts_theme.c
             src/ts_render_damage.c src/ts_waveform_cache.c
             src/ts_cdp_recipe.c src/ts_cdp_adapter.c src/ts_cdp_portal.c src/ts_transform.c
             src/ts_dsp_transform.c src/ts_exchange.c src/ts_waveform_display.c
             src/ts_audio_import.c src/ts_pcm_cache.c src/ts_reaper_import.c src/ts_spatial_source.c src/ts_spatial_encoder.c src/ts_media_relink.c src/ts_reaper_preview.c src/ts_reaper_preview_mosaic.c src/ts_ui.c src/ts_tracker_tapehead.c
             third_party/tapehead/ft2_fasttracks_core.c)
target_include_directories(tapesister_core PUBLIC include PRIVATE ${miniaudio_SOURCE_DIR} ${CMAKE_BINARY_DIR})
target_link_libraries(tapesister_core PRIVATE tapesister_sunvox)
target_sources(tapesister_core PRIVATE src/ts_counterweight.c src/ts_counterweight_audio.c)
target_sources(tapesister_core PRIVATE src/ts_tessa_shape.c src/ts_spectral.c src/ts_recall_osc.c src/ts_master_clock.c src/ts_loop_capture.c src/ts_mosaic_gallery.c src/ts_pedalboard.c src/ts_sister_sunvox.c src/ts_modulation.c src/ts_matrix_modulation.c)
target_link_libraries(tapesister_core PUBLIC m)
if(WIN32)
  target_link_libraries(tapesister_core PUBLIC ws2_32 mpr bcrypt)
endif()
add_executable(tapesister_matrix_benchmark EXCLUDE_FROM_ALL tools/benchmark_matrix.c)
target_link_libraries(tapesister_matrix_benchmark PRIVATE tapesister_core)
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(tapesister_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

option(TAPESISTER_BUILD_SDL "Build the playable SDL2 instrument" ON)
option(TAPESISTER_ENABLE_MIDI "Enable RtMidi note input" ON)
option(TAPESISTER_BUNDLE_CDP8
       "Build and stage the pinned CDP8 runtime beside TapeSister" ON)
if(TAPESISTER_BUNDLE_CDP8)
  include(cmake/CDP8Runtime.cmake)
endif()
if(TAPESISTER_BUILD_SDL)
  # Keep the standalone operator guide beside local builds, including doc-only updates.
  configure_file(docs/SKYDIVE.txt docs/SKYDIVE.txt COPYONLY)
  find_package(SDL2 2.0.18 REQUIRED)
  include(cmake/VideoRuntime.cmake)
  target_sources(tapesister_core PRIVATE src/ts_mandala_sdl.c src/ts_session_log.c)
  if(WIN32)
    target_link_libraries(tapesister_core PUBLIC psapi)
  endif()
  target_link_libraries(tapesister_core PUBLIC SDL2::SDL2)
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_executable(tapesister_duet_tests tests/test_duet.c)
    target_link_libraries(tapesister_duet_tests PRIVATE SDL2::SDL2 m ${CMAKE_DL_LIBS})
    target_compile_options(tapesister_duet_tests PRIVATE -UNDEBUG)
    add_test(NAME tapesister_duet_tests COMMAND tapesister_duet_tests)
    add_test(NAME performance_input_duet_sustain COMMAND tapesister_duet_tests --sustain)
    set_tests_properties(tapesister_duet_tests performance_input_duet_sustain PROPERTIES TIMEOUT 30 LABELS "duet")
  endif()
  include(cmake/TapeHeadEmbedded.cmake)
  enable_language(CXX)
  add_executable(tapesister_asio_adapter_tests tests/test_asio_backend.cpp src/ts_asio_backend.cpp)
  target_compile_features(tapesister_asio_adapter_tests PRIVATE cxx_std_11)
  target_include_directories(tapesister_asio_adapter_tests PRIVATE tests/asio_fixture include)
  target_link_libraries(tapesister_asio_adapter_tests PRIVATE SDL2::SDL2)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(tapesister_asio_adapter_tests PRIVATE -UNDEBUG -Wall -Wextra)
  endif()
  add_executable(tapesister_jack_backend_tests tests/test_jack_backend.c)
  target_link_libraries(tapesister_jack_backend_tests PRIVATE SDL2::SDL2 tapesister_core)

  # Stamp replay logs with the exact checkout used by Actions / local builds.
  execute_process(COMMAND git describe --always --dirty
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    OUTPUT_VARIABLE TAPESISTER_LIVE_TEST_REVISION OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET)
  if(NOT TAPESISTER_LIVE_TEST_REVISION)
    set(TAPESISTER_LIVE_TEST_REVISION "unknown")
  endif()
  # main_sdl.c is the one canonical callback/application translation unit.
  add_executable(tapesister src/main_sdl.c src/tape_link.c
                            src/tape_companion.c src/ts_startup_diag.c
                            src/ts_midi_input.c)
  if(WIN32)
    enable_language(RC)
    set(TAPESISTER_WINDOWS_ICON
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon/tapesister.ico")
    configure_file(src/tapesister.rc.in
                   "${CMAKE_CURRENT_BINARY_DIR}/tapesister.rc" @ONLY)
    target_sources(tapesister PRIVATE
                   "${CMAKE_CURRENT_BINARY_DIR}/tapesister.rc")
    set_target_properties(tapesister PROPERTIES OUTPUT_NAME "TapeSister")
  endif()
  target_compile_definitions(tapesister PRIVATE TS_LIVE_TEST_REVISION="${TAPESISTER_LIVE_TEST_REVISION}")
  target_include_directories(tapesister PRIVATE third_party)
  target_link_libraries(tapesister PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)

  # Stage 09 dry-input transport. Windows uses the existing CNG dependency.
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(OpenSSL QUIET)
    if(OpenSSL_FOUND)
      foreach(duet_target tapesister tapesister_duet_tests)
        target_compile_definitions(${duet_target} PRIVATE DU_OPENSSL)
        target_link_libraries(${duet_target} PRIVATE OpenSSL::Crypto)
      endforeach()
    endif()
  endif()

  # Optional composition utility; uses the canonical application callback.
  add_executable(tapesister_compose EXCLUDE_FROM_ALL tools/compose_native.c
    src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
  target_include_directories(tapesister_compose PRIVATE third_party)
  target_link_libraries(tapesister_compose PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
  if(UNIX AND NOT APPLE)
    target_link_libraries(tapesister_compose PRIVATE rt)
  endif()
  # Explicit headless project benchmark. Validation/hashing/file I/O are kept
  # outside callback timing; this is not a physical-device underrun test.
  add_executable(tapesister_audio_benchmark EXCLUDE_FROM_ALL tools/benchmark_audio_callback.c
    src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
  target_include_directories(tapesister_audio_benchmark PRIVATE third_party)
  target_link_libraries(tapesister_audio_benchmark PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND (WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux"))
    target_sources(tapesister_audio_benchmark PRIVATE tools/sunvox_benchmark_seed.cpp)
    target_include_directories(tapesister_audio_benchmark PRIVATE $<TARGET_PROPERTY:tapesister_sunvox,INCLUDE_DIRECTORIES>)
    target_compile_definitions(tapesister_audio_benchmark PRIVATE TS_SUNVOX_BENCHMARK_SEED)
    target_link_options(tapesister_audio_benchmark PRIVATE "-Wl,--wrap=_Z8stime_nsv")
  endif()
  if(UNIX AND NOT APPLE)
    target_link_libraries(tapesister_audio_benchmark PRIVATE rt)
  endif()
  if(MINGW)
    target_link_options(tapesister_audio_benchmark PRIVATE "-Wl,--stack,16777216")
  endif()
  add_custom_command(TARGET tapesister POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:tapesister>/licenses/tapehead"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/tapehead/CODE-LICENSE.txt"
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/tapehead/FONTS-LICENSE.txt"
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/tapehead/UPSTREAM.md"
      "$<TARGET_FILE_DIR:tapesister>/licenses/tapehead"
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:tapesister>/licenses/tapehead/application"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/tapehead/application/LICENSE"
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/tapehead/application/src/LICENSE.txt"
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/tapehead/application/SOURCES.json"
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/tapehead/application/README.md"
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/tapehead/application/embedded.patch"
      "$<TARGET_FILE_DIR:tapesister>/licenses/tapehead/application")
  add_custom_command(TARGET tapesister POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:tapesister>/licenses/atk"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/atk/COPYING"
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/atk/COPYING.LESSER"
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/atk/foa_transform.h"
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/atk/UPSTREAM.md"
      "$<TARGET_FILE_DIR:tapesister>/licenses/atk")
  if(WIN32)
    enable_language(CXX)
    add_library(tapesister_asio STATIC src/ts_asio_backend.cpp
      third_party/rtaudio/RtAudio.cpp
      third_party/rtaudio/include/asio.cpp
      third_party/rtaudio/include/asiodrivers.cpp
      third_party/rtaudio/include/asiolist.cpp
      third_party/rtaudio/include/iasiothiscallresolver.cpp)
    target_compile_features(tapesister_asio PRIVATE cxx_std_11)
    target_include_directories(tapesister_asio PUBLIC include PRIVATE
      third_party/rtaudio third_party/rtaudio/include)
    target_compile_definitions(tapesister_asio PRIVATE __WINDOWS_ASIO__)
    target_link_libraries(tapesister_asio PUBLIC SDL2::SDL2 PRIVATE ole32 winmm uuid)
    target_compile_definitions(tapesister PRIVATE TAPESISTER_HAS_ASIO)
    target_link_libraries(tapesister PRIVATE tapesister_asio)
    add_custom_command(TARGET tapesister POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:tapesister>/licenses/rtaudio"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/third_party/rtaudio/LICENSE"
        "${CMAKE_CURRENT_SOURCE_DIR}/third_party/rtaudio/UPSTREAM.md"
        "${CMAKE_CURRENT_SOURCE_DIR}/third_party/rtaudio/include/asioinfo.txt"
        "$<TARGET_FILE_DIR:tapesister>/licenses/rtaudio")
  endif()
  if(UNIX AND NOT APPLE)
    target_link_libraries(tapesister PRIVATE rt)
  endif()
  if(WIN32)
    target_compile_definitions(tapesister PRIVATE SDL_MAIN_HANDLED)
  endif()
  set(TAPESISTER_MIDI_AVAILABLE OFF)
  if(TAPESISTER_ENABLE_MIDI)
    if(WIN32 OR APPLE)
      set(TAPESISTER_MIDI_AVAILABLE ON)
    elseif(UNIX)
      find_package(ALSA QUIET)
      if(ALSA_FOUND)
        set(TAPESISTER_MIDI_AVAILABLE ON)
      else()
        message(WARNING "ALSA development files not found; building without MIDI input")
      endif()
    endif()
  endif()
  if(TAPESISTER_MIDI_AVAILABLE)
    enable_language(CXX)
    set(CMAKE_CXX_STANDARD 11)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
    target_sources(tapesister PRIVATE
      third_party/rtmidi/RtMidi.cpp
      third_party/rtmidi/rtmidi_c.cpp)
    target_compile_definitions(tapesister PRIVATE TAPESISTER_HAS_MIDI)
    if(WIN32)
      target_compile_definitions(tapesister PRIVATE __WINDOWS_MM__)
      target_link_libraries(tapesister PRIVATE winmm)
    elseif(APPLE)
      find_library(COREMIDI CoreMIDI REQUIRED)
      find_library(COREFOUNDATION CoreFoundation REQUIRED)
      target_compile_definitions(tapesister PRIVATE __MACOSX_CORE__)
      target_link_libraries(tapesister PRIVATE ${COREMIDI} ${COREFOUNDATION})
    else()
      find_package(Threads REQUIRED)
      target_compile_definitions(tapesister PRIVATE __LINUX_ALSA__)
      target_link_libraries(tapesister PRIVATE ALSA::ALSA Threads::Threads dl)
    endif()
  endif()
  # Keep the enlarged Windows stack reserve as defense-in-depth after PR35's
  # REC-bank storage was moved off the main-thread stack.
  if(MINGW)
    target_link_options(tapesister PRIVATE "-Wl,--stack,16777216")

    # Explorer does not inherit MSYS2's /ucrt64/bin PATH.  Keep the build-tree
    # executable portable by placing the matching SDL and MinGW runtime DLLs
    # beside it after every link.  In particular, RtMidi enables C++ and adds
    # libstdc++ to an application that was previously C-only.
    set(TAPESISTER_MINGW_RUNTIME_COMPILER "${CMAKE_C_COMPILER}")
    if(TAPESISTER_MIDI_AVAILABLE OR WIN32)
      set(TAPESISTER_MINGW_RUNTIME_COMPILER "${CMAKE_CXX_COMPILER}")
    endif()
    get_filename_component(TAPESISTER_MINGW_BIN_DIR
                           "${TAPESISTER_MINGW_RUNTIME_COMPILER}" DIRECTORY)

    function(tapesister_resolve_mingw_dll output_variable dll_name)
      execute_process(
        COMMAND "${TAPESISTER_MINGW_RUNTIME_COMPILER}"
                "-print-file-name=${dll_name}"
        OUTPUT_VARIABLE resolved_dll
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET)
      if(NOT IS_ABSOLUTE "${resolved_dll}" OR
         NOT EXISTS "${resolved_dll}")
        unset(resolved_dll)
        unset(resolved_dll CACHE)
        find_file(resolved_dll
          NAMES "${dll_name}"
          HINTS
            "${TAPESISTER_MINGW_BIN_DIR}"
            "$ENV{MINGW_PREFIX}/bin"
            "$ENV{MSYSTEM_PREFIX}/bin"
          NO_DEFAULT_PATH)
      endif()
      if(EXISTS "${resolved_dll}")
        set(${output_variable} "${resolved_dll}" PARENT_SCOPE)
      else()
        set(${output_variable} "" PARENT_SCOPE)
      endif()
    endfunction()

    set(TAPESISTER_WINDOWS_RUNTIME_DLL_NAMES SDL2.dll)
    if(TAPESISTER_MIDI_AVAILABLE)
      list(APPEND TAPESISTER_WINDOWS_RUNTIME_DLL_NAMES
        libstdc++-6.dll
        libwinpthread-1.dll)
    endif()
    list(APPEND TAPESISTER_WINDOWS_RUNTIME_DLL_NAMES
      libgcc_s_seh-1.dll
      libgcc_s_sjlj-1.dll
      libgcc_s_dw2-1.dll)
    set(TAPESISTER_WINDOWS_RUNTIME_DLLS "")
    set(TAPESISTER_MINGW_GCC_RUNTIME_FOUND OFF)
    foreach(runtime_name IN LISTS TAPESISTER_WINDOWS_RUNTIME_DLL_NAMES)
      tapesister_resolve_mingw_dll(runtime_path "${runtime_name}")
      if(runtime_path)
        list(APPEND TAPESISTER_WINDOWS_RUNTIME_DLLS "${runtime_path}")
        if(runtime_name MATCHES "^libgcc_s_.*\\.dll$")
          set(TAPESISTER_MINGW_GCC_RUNTIME_FOUND ON)
        endif()
      elseif(runtime_name STREQUAL "SDL2.dll" OR
             ((TAPESISTER_MIDI_AVAILABLE OR WIN32) AND
              (runtime_name STREQUAL "libstdc++-6.dll" OR
               runtime_name STREQUAL "libwinpthread-1.dll")))
        message(FATAL_ERROR
          "Required Windows runtime ${runtime_name} was not found beside "
          "the MinGW compiler (${TAPESISTER_MINGW_BIN_DIR})")
      endif()
    endforeach()
    if(NOT TAPESISTER_MINGW_GCC_RUNTIME_FOUND)
      message(FATAL_ERROR
        "No supported MinGW libgcc runtime DLL was found beside the compiler")
    endif()
    list(REMOVE_DUPLICATES TAPESISTER_WINDOWS_RUNTIME_DLLS)
    foreach(runtime_dll IN LISTS TAPESISTER_WINDOWS_RUNTIME_DLLS)
      add_custom_command(TARGET tapesister POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${runtime_dll}" "$<TARGET_FILE_DIR:tapesister>"
        VERBATIM)
    endforeach()
  endif()
  add_custom_command(TARGET tapesister POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:tapesister>/assets"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/tapesister_splash.png"
            "$<TARGET_FILE_DIR:tapesister>/assets/tapesister_splash.png"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/tapesister_credits.png"
            "$<TARGET_FILE_DIR:tapesister>/assets/tapesister_credits.png"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/counterweight-stage.png"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/counterweight-shaft.png"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/counterweight-elements.png"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/counterweight-gates.png"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/counterweight-pieces.png"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/counterweight-zoya.png"
            "$<TARGET_FILE_DIR:tapesister>/assets/"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/palette.pal"
            "$<TARGET_FILE_DIR:tapesister>/assets/palette.pal"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/tracksister.pal"
            "$<TARGET_FILE_DIR:tapesister>/assets/tracksister.pal"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/tapesister.ini.example"
            "$<TARGET_FILE_DIR:tapesister>/tapesister.ini.example"
    COMMENT "Copying TapeSister runtime artwork and palette")
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/tapesister_welcome.wav")
    add_custom_command(TARGET tapesister POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
              "${CMAKE_CURRENT_SOURCE_DIR}/assets/tapesister_welcome.wav"
              "$<TARGET_FILE_DIR:tapesister>/assets/tapesister_welcome.wav"
      COMMENT "Copying TapeSister welcome sample")
  endif()
  if(TAPESISTER_BUNDLE_CDP8)
    tapesister_add_cdp8_runtime(tapesister)
  endif()
endif()

enable_testing()
if(TAPESISTER_BUILD_SDL)
  add_test(NAME tapesister_asio_adapter_tests COMMAND tapesister_asio_adapter_tests)
  add_test(NAME tapesister_jack_backend_tests COMMAND tapesister_jack_backend_tests)
endif()
add_executable(tapesister_core_tests tests/test_core.c)
target_link_libraries(tapesister_core_tests PRIVATE tapesister_core)
add_test(NAME tapesister_core_tests COMMAND tapesister_core_tests)

add_executable(tapesister_browser_tests tests/test_browser.c src/ts_browser.c)
target_include_directories(tapesister_browser_tests PRIVATE include)
if(WIN32)
  target_link_libraries(tapesister_browser_tests PRIVATE mpr)
endif()
add_test(NAME tapesister_browser_tests COMMAND tapesister_browser_tests)

add_executable(tapesister_audio_frame_tests tests/test_audio_frame.c)
target_link_libraries(tapesister_audio_frame_tests PRIVATE tapesister_core)
add_test(NAME tapesister_audio_frame_tests COMMAND tapesister_audio_frame_tests)

add_executable(test_audio_lifecycle tests/test_audio_lifecycle.c)
target_link_libraries(test_audio_lifecycle PRIVATE tapesister_core)
add_test(NAME test_audio_lifecycle COMMAND test_audio_lifecycle)

add_executable(test_live_link tests/test_live_link.c src/tape_link.c)
target_include_directories(test_live_link PRIVATE src)
target_link_libraries(test_live_link PRIVATE m)
if(UNIX AND NOT APPLE)
  target_link_libraries(test_live_link PRIVATE rt)
endif()
add_test(NAME test_live_link COMMAND test_live_link)

find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
  add_test(NAME test_live_test_logs
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_live_test_logs.py")
  add_test(NAME test_audio_hardening_structure
    COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_audio_hardening_structure.py")
  add_test(NAME test_companion_focus_structure
    COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_companion_focus_structure.py")
  add_test(NAME test_identity_packaging
    COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_identity_packaging.py")
  if(TAPESISTER_BUILD_SDL AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_test(NAME tapesister_linux_startup
      COMMAND "${Python3_EXECUTABLE}"
              "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_linux_startup.py"
              "$<TARGET_FILE:tapesister>")
    set_tests_properties(tapesister_linux_startup PROPERTIES TIMEOUT 60)
  endif()
endif()

if(TAPESISTER_BUILD_SDL AND TAPESISTER_BUNDLE_CDP8)
  add_executable(tapesister_cdp_native_smoke tests/test_cdp_native_smoke.c)
  target_link_libraries(tapesister_cdp_native_smoke PRIVATE tapesister_core)
  add_dependencies(tapesister_cdp_native_smoke tapesister)
  add_test(NAME tapesister_cdp_native_smoke
    COMMAND tapesister_cdp_native_smoke
            "$<TARGET_FILE_DIR:tapesister>/cdp/bin"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/tapesister_welcome.wav")
endif()

foreach(stereo_test IN ITEMS stereo_gestures audio_mixer note_bank_stereo performance_stereo
                             capture_stereo performance_recorder
                             external_input_channels
                             input_ownership realtime_diagnostics)
  add_executable(test_${stereo_test} tests/test_${stereo_test}.c)
  target_link_libraries(test_${stereo_test} PRIVATE tapesister_core)
  add_test(NAME test_${stereo_test} COMMAND test_${stereo_test})
endforeach()

foreach(sister_test IN ITEMS dsp_cache sister_buffer sister_resize sister_heads sister_transport
                             sister_modulation sister_feedback sister_stereo
                             sister_weave
                             sister_effect_routing
                             sister_post_fx sister_fallout sister_limiter
                             sister_duck_filter sister_snapshot
                             sister_routes
                             sister_runtime sister_source_mask sister_capture
                             sister_performance_sources sister_recursion
                             sister_lifecycle sister_visibility sister_ui_model
                             sister_wave_snapshot waveform_display_modes
                             sister_source_ui sister_capture_ui sister_palette
                             sister_ghost_tone sister_preset
                             sister_project_state sister_pathological)
  add_executable(test_${sister_test} tests/test_${sister_test}.c)
  target_link_libraries(test_${sister_test} PRIVATE tapesister_core)
  add_test(NAME test_${sister_test} COMMAND test_${sister_test})
endforeach()

add_custom_target(stress-sister
  COMMAND test_sister_pathological --certify
  DEPENDS test_sister_pathological
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
  COMMENT "Running deterministic two-hour Sister certification soak")

add_executable(test_realtime_edits tests/test_realtime_edits.c)
target_link_libraries(test_realtime_edits PRIVATE tapesister_core)
add_test(NAME test_realtime_edits COMMAND test_realtime_edits)

add_executable(benchmark_sister_callback EXCLUDE_FROM_ALL
               tests/benchmark_sister_callback.c)
target_link_libraries(benchmark_sister_callback PRIVATE tapesister_core)
add_custom_target(benchmark-sister
  COMMAND benchmark_sister_callback 2000000 256
  DEPENDS benchmark_sister_callback
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
  COMMENT "Running optional Sister callback benchmark")

add_executable(tapesister_sample_channels_tests tests/test_sample_channels.c)
target_link_libraries(tapesister_sample_channels_tests PRIVATE tapesister_core)
add_test(NAME tapesister_sample_channels_tests COMMAND tapesister_sample_channels_tests)

add_executable(tapesister_tsr27_tests tests/test_tsr27.c)
target_link_libraries(tapesister_tsr27_tests PRIVATE tapesister_core)
add_test(NAME tapesister_tsr27_tests COMMAND tapesister_tsr27_tests)

add_executable(tapesister_wav_channels_tests tests/test_wav_channels.c)
target_link_libraries(tapesister_wav_channels_tests PRIVATE tapesister_core)
add_test(NAME tapesister_wav_channels_tests COMMAND tapesister_wav_channels_tests)

add_executable(tapesister_reaper_import_tests tests/test_reaper_import.c)
target_link_libraries(tapesister_reaper_import_tests PRIVATE tapesister_core)
add_test(NAME tapesister_reaper_import_tests COMMAND tapesister_reaper_import_tests)
add_executable(tapesister_spatial_source_tests tests/test_spatial_source.c)
target_link_libraries(tapesister_spatial_source_tests PRIVATE tapesister_core)
add_test(NAME tapesister_spatial_source_tests COMMAND tapesister_spatial_source_tests)
add_executable(tapesister_spatial_encoder_tests tests/test_spatial_encoder.c)
target_link_libraries(tapesister_spatial_encoder_tests PRIVATE tapesister_core)
add_test(NAME tapesister_spatial_encoder_tests COMMAND tapesister_spatial_encoder_tests)
add_executable(tapesister_media_relink_tests tests/test_media_relink.c)
target_link_libraries(tapesister_media_relink_tests PRIVATE tapesister_core)
add_test(NAME tapesister_media_relink_tests COMMAND tapesister_media_relink_tests)
add_executable(tapesister_reaper_preview_tests tests/test_reaper_preview.c)
target_link_libraries(tapesister_reaper_preview_tests PRIVATE tapesister_core)
add_test(NAME tapesister_reaper_preview_tests COMMAND tapesister_reaper_preview_tests)
add_executable(tapesister_reaper_preview_mosaic_tests tests/test_reaper_preview_mosaic.c)
target_link_libraries(tapesister_reaper_preview_mosaic_tests PRIVATE tapesister_core)
add_test(NAME tapesister_reaper_preview_mosaic_tests COMMAND tapesister_reaper_preview_mosaic_tests)

add_executable(tapesister_audio_import_tests tests/test_audio_import.c)
target_link_libraries(tapesister_audio_import_tests PRIVATE tapesister_core)
add_test(NAME tapesister_audio_import_tests COMMAND tapesister_audio_import_tests)
add_executable(tapesister_sample_folder_tests tests/test_sample_folder.c)
target_link_libraries(tapesister_sample_folder_tests PRIVATE tapesister_core)
add_test(NAME tapesister_sample_folder_tests COMMAND tapesister_sample_folder_tests)

add_executable(tapesister_smear_tests tests/test_smear.c)
target_link_libraries(tapesister_smear_tests PRIVATE tapesister_core)
add_test(NAME tapesister_smear_tests COMMAND tapesister_smear_tests)

add_executable(tapesister_tear_tests tests/test_tear.c)
target_link_libraries(tapesister_tear_tests PRIVATE tapesister_core)
add_test(NAME tapesister_tear_tests COMMAND tapesister_tear_tests)

add_executable(tapesister_bank_tests tests/test_bank.c)
target_link_libraries(tapesister_bank_tests PRIVATE tapesister_core)
add_test(NAME tapesister_bank_tests COMMAND tapesister_bank_tests)

add_executable(tapesister_editor_contract_tests tests/test_editor_contract.c)
target_link_libraries(tapesister_editor_contract_tests PRIVATE tapesister_core)
add_test(NAME tapesister_editor_contract_tests COMMAND tapesister_editor_contract_tests)

add_executable(tapesister_canvas_tests tests/test_canvas.c)
target_link_libraries(tapesister_canvas_tests PRIVATE tapesister_core)
add_test(NAME tapesister_canvas_tests COMMAND tapesister_canvas_tests)

add_executable(tapesister_capture_tests tests/test_capture.c)
target_link_libraries(tapesister_capture_tests PRIVATE tapesister_core)
add_test(NAME tapesister_capture_tests COMMAND tapesister_capture_tests)

add_executable(tapesister_performance_tests tests/test_performance.c)
target_link_libraries(tapesister_performance_tests PRIVATE tapesister_core)
add_test(NAME tapesister_performance_tests COMMAND tapesister_performance_tests)

add_executable(tapesister_keyboard_sequence_tests tests/test_keyboard_sequence.c)
target_link_libraries(tapesister_keyboard_sequence_tests PRIVATE tapesister_core)
add_test(NAME tapesister_keyboard_sequence_tests COMMAND tapesister_keyboard_sequence_tests)
add_executable(tapesister_master_clock_tests tests/test_master_clock.c)
target_link_libraries(tapesister_master_clock_tests PRIVATE tapesister_core)
add_test(NAME tapesister_master_clock_tests COMMAND tapesister_master_clock_tests)

add_executable(tapesister_midi_tests tests/test_midi.c src/ts_midi_input.c)
target_link_libraries(tapesister_midi_tests PRIVATE tapesister_core)
add_test(NAME tapesister_midi_tests COMMAND tapesister_midi_tests)

add_executable(tapesister_external_record_tests tests/test_external_record.c)
target_link_libraries(tapesister_external_record_tests PRIVATE tapesister_core)
add_test(NAME tapesister_external_record_tests COMMAND tapesister_external_record_tests)

add_executable(tapesister_input_monitor_tests tests/test_input_monitor.c)
target_link_libraries(tapesister_input_monitor_tests PRIVATE tapesister_core)
add_test(NAME tapesister_input_monitor_tests COMMAND tapesister_input_monitor_tests)
add_executable(tapesister_performance_input_tests tests/test_performance_input.c)
target_link_libraries(tapesister_performance_input_tests PRIVATE tapesister_core)
add_test(NAME tapesister_performance_input_tests COMMAND tapesister_performance_input_tests)

add_executable(tapesister_capture_archive_tests tests/test_capture_archive.c)
target_link_libraries(tapesister_capture_archive_tests PRIVATE tapesister_core)
add_test(NAME tapesister_capture_archive_tests COMMAND tapesister_capture_archive_tests)

add_executable(tapesister_sample_pages_tests tests/test_sample_pages.c)
target_link_libraries(tapesister_sample_pages_tests PRIVATE tapesister_core)
add_test(NAME tapesister_sample_pages_tests COMMAND tapesister_sample_pages_tests)

add_executable(tapesister_mosaic_envelopes_tests tests/test_mosaic_envelopes.c)
target_link_libraries(tapesister_mosaic_envelopes_tests PRIVATE tapesister_core)
add_test(NAME mosaic_envelopes_exact COMMAND tapesister_mosaic_envelopes_tests)
set_tests_properties(mosaic_envelopes_exact PROPERTIES TIMEOUT 120)

add_executable(tapesister_live_routes_tests tests/test_live_playback_routes.c)
target_link_libraries(tapesister_live_routes_tests PRIVATE tapesister_core)
add_test(NAME live_playback_routes_exact COMMAND tapesister_live_routes_tests)
add_executable(tapesister_live_rings_tests tests/test_live_playback_rings.c)
target_link_libraries(tapesister_live_rings_tests PRIVATE tapesister_core)
add_test(NAME live_playback_rings_exact COMMAND tapesister_live_rings_tests)
set_tests_properties(live_playback_routes_exact live_playback_rings_exact PROPERTIES TIMEOUT 120)

add_executable(tapesister_mosaic_gallery_tests tests/test_mosaic_gallery.c)
target_link_libraries(tapesister_mosaic_gallery_tests PRIVATE tapesister_core)
add_test(NAME tapesister_mosaic_gallery_tests COMMAND tapesister_mosaic_gallery_tests)
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/gallery-fixtures")
set_tests_properties(tapesister_mosaic_gallery_tests PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/gallery-fixtures")
add_executable(tapesister_project_save_tests tests/test_project_save.c)
target_link_libraries(tapesister_project_save_tests PRIVATE tapesister_core)
add_test(NAME tapesister_project_save_tests COMMAND tapesister_project_save_tests)
add_executable(tapesister_save_codecs_tests tests/test_save_codecs.c)
target_include_directories(tapesister_save_codecs_tests PRIVATE ${miniaudio_SOURCE_DIR})
target_link_libraries(tapesister_save_codecs_tests PRIVATE tapesister_core)
add_test(NAME tapesister_save_codecs_tests COMMAND tapesister_save_codecs_tests)
add_executable(tapesister_shared_audio_tests tests/test_shared_audio.c)
target_link_libraries(tapesister_shared_audio_tests PRIVATE tapesister_core)
add_test(NAME tapesister_shared_audio_tests COMMAND tapesister_shared_audio_tests)
add_executable(tapesister_portable_save_tests tests/test_portable_save.c)
target_link_libraries(tapesister_portable_save_tests PRIVATE tapesister_core)
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/portable-save-test")
add_test(NAME tapesister_portable_save_tests COMMAND tapesister_portable_save_tests)
set_tests_properties(tapesister_portable_save_tests PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/portable-save-test")
add_executable(tapesister_tracker_playback_tests tests/test_tracker_playback.c)
target_link_libraries(tapesister_tracker_playback_tests PRIVATE tapesister_core)
add_test(NAME tapesister_tracker_playback_tests COMMAND tapesister_tracker_playback_tests)
add_executable(tapesister_tracker_edit_tests tests/test_tracker_edit.c)
target_link_libraries(tapesister_tracker_edit_tests PRIVATE tapesister_core)
add_test(NAME tapesister_tracker_edit_tests COMMAND tapesister_tracker_edit_tests)

add_executable(tapesister_sister_tracker_tests tests/test_sister_tracker.c)
target_link_libraries(tapesister_sister_tracker_tests PRIVATE tapesister_core)
add_test(NAME tapesister_sister_tracker_tests COMMAND tapesister_sister_tracker_tests)
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/sistertracker-fixtures")
set_tests_properties(tapesister_sister_tracker_tests PROPERTIES
                    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/sistertracker-fixtures")

add_executable(tapesister_audio_config_tests tests/test_audio_config.c)
target_link_libraries(tapesister_audio_config_tests PRIVATE tapesister_core)
add_test(NAME tapesister_audio_config_tests COMMAND tapesister_audio_config_tests)

# Opt-in real-CDP audit harness: requires TS_TEST_CDP_BIN and is not a CTest gate.
add_executable(tapesister_portal_expansion_tests tests/test_portal_expansion.c)
target_link_libraries(tapesister_portal_expansion_tests PRIVATE tapesister_core)
add_executable(tapesister_portal_tests tests/test_cdp_portal.c)
target_link_libraries(tapesister_portal_tests PRIVATE tapesister_core)
add_test(NAME tapesister_portal_tests COMMAND tapesister_portal_tests)
add_executable(tapesister_supersaw_tests tests/test_supersaw.c)
target_link_libraries(tapesister_supersaw_tests PRIVATE tapesister_core)
add_test(NAME tapesister_supersaw_tests COMMAND tapesister_supersaw_tests)
add_executable(tapesister_fm_directions_tests tests/test_fm_directions.c)
target_link_libraries(tapesister_fm_directions_tests PRIVATE tapesister_core)
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(tapesister_fm_directions_tests PRIVATE -UNDEBUG)
endif()
add_test(NAME tapesister_fm_directions_tests COMMAND tapesister_fm_directions_tests)
add_executable(tapesister_source_route_tests tests/test_source_route.c)
target_link_libraries(tapesister_source_route_tests PRIVATE tapesister_core)
add_test(NAME tapesister_source_route_tests COMMAND tapesister_source_route_tests)
add_executable(tapesister_source_route_send_tests tests/test_source_sends.c)
target_link_libraries(tapesister_source_route_send_tests PRIVATE tapesister_core)
add_test(NAME tapesister_source_route_send_tests COMMAND tapesister_source_route_send_tests)
add_executable(tapesister_spatial_tests tests/test_spatial.c)
target_link_libraries(tapesister_spatial_tests PRIVATE tapesister_core)
add_test(NAME tapesister_spatial_tests COMMAND tapesister_spatial_tests)
if(TAPESISTER_BUILD_SDL)
  # Exercise the real CFG/session code and ASIO adapter with deterministic
  # duplex drivers on both Linux and Windows, without requiring hardware.
  add_executable(tapesister_audio_reconfigure_tests tests/test_audio_reconfigure.c
    tests/asio_fixture/driver_state.cpp src/ts_asio_backend.cpp
    src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
  target_compile_definitions(tapesister_audio_reconfigure_tests PRIVATE TAPESISTER_HAS_ASIO)
  target_compile_features(tapesister_audio_reconfigure_tests PRIVATE cxx_std_11)
  target_include_directories(tapesister_audio_reconfigure_tests PRIVATE tests/asio_fixture third_party)
  target_link_libraries(tapesister_audio_reconfigure_tests PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
  if(UNIX AND NOT APPLE)
    target_link_libraries(tapesister_audio_reconfigure_tests PRIVATE rt)
  endif()
  if(MINGW)
    target_link_options(tapesister_audio_reconfigure_tests PRIVATE "-Wl,--stack,16777216")
  endif()
  add_test(NAME tapesister_audio_reconfigure_tests COMMAND tapesister_audio_reconfigure_tests)
  add_executable(tapesister_source_route_controller_tests tests/test_source_route_controller.c
    src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
  target_include_directories(tapesister_source_route_controller_tests PRIVATE third_party)
  target_link_libraries(tapesister_source_route_controller_tests PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
  if(UNIX AND NOT APPLE)
    target_link_libraries(tapesister_source_route_controller_tests PRIVATE rt)
  endif()
  add_test(NAME tapesister_source_route_controller_tests COMMAND tapesister_source_route_controller_tests)
  add_test(NAME tapesister_source_route_audition_tests COMMAND tapesister_source_route_controller_tests --tile-audition)
  add_test(NAME tapesister_f11_cockpit_tests COMMAND tapesister_source_route_controller_tests --cockpit)
  add_test(NAME tapesister_clock_routing_tests COMMAND tapesister_source_route_controller_tests --clock)
  add_executable(tapesister_spatial_controller_tests tests/test_spatial_controller.c
    src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
  target_include_directories(tapesister_spatial_controller_tests PRIVATE third_party)
  target_link_libraries(tapesister_spatial_controller_tests PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
  if(UNIX AND NOT APPLE)
    target_link_libraries(tapesister_spatial_controller_tests PRIVATE rt)
  endif()
  add_test(NAME tapesister_spatial_controller_tests COMMAND tapesister_spatial_controller_tests)
  add_executable(tapesister_matrix_spatial_controller_tests tests/test_matrix_spatial_controller.c
    src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
  target_include_directories(tapesister_matrix_spatial_controller_tests PRIVATE third_party)
  target_link_libraries(tapesister_matrix_spatial_controller_tests PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
  if(UNIX AND NOT APPLE)
    target_link_libraries(tapesister_matrix_spatial_controller_tests PRIVATE rt)
  endif()
  if(MINGW)
    target_link_options(tapesister_matrix_spatial_controller_tests PRIVATE "-Wl,--stack,16777216")
  endif()
  add_test(NAME tapesister_matrix_spatial_controller_tests COMMAND tapesister_matrix_spatial_controller_tests)
  add_executable(tapesister_live_test_tests tests/test_live_test.c
    src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
  target_compile_definitions(tapesister_live_test_tests PRIVATE TS_LIVE_TEST_REVISION="${TAPESISTER_LIVE_TEST_REVISION}")
  target_include_directories(tapesister_live_test_tests PRIVATE third_party)
  target_link_libraries(tapesister_live_test_tests PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
  if(UNIX AND NOT APPLE)
    target_link_libraries(tapesister_live_test_tests PRIVATE rt)
  endif()
  if(MINGW)
    target_link_options(tapesister_live_test_tests PRIVATE "-Wl,--stack,16777216")
  endif()
  add_test(NAME tapesister_live_test_tests COMMAND tapesister_live_test_tests)
endif()
add_executable(tapesister_fm_unison_tests tests/test_fm_unison.c)
target_link_libraries(tapesister_fm_unison_tests PRIVATE tapesister_core)
add_test(NAME tapesister_fm_unison_tests COMMAND tapesister_fm_unison_tests)
add_executable(tapesister_render_supersaw EXCLUDE_FROM_ALL tests/render_supersaw.c)
target_link_libraries(tapesister_render_supersaw PRIVATE tapesister_core)
if(TAPESISTER_BUILD_SDL)
  add_executable(tapesister_portal_controller_tests tests/test_portal_controller.c
                 src/tape_link.c src/tape_companion.c src/ts_startup_diag.c
                 src/ts_midi_input.c)
  target_include_directories(tapesister_portal_controller_tests PRIVATE third_party)
  target_link_libraries(tapesister_portal_controller_tests PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
  if(WIN32)
    target_compile_definitions(tapesister_portal_controller_tests PRIVATE SDL_MAIN_HANDLED)
  elseif(UNIX AND NOT APPLE)
    target_link_libraries(tapesister_portal_controller_tests PRIVATE rt)
  endif()
  add_test(NAME tapesister_portal_controller_tests COMMAND tapesister_portal_controller_tests)
  add_executable(tapesister_preview_loop_tests tests/test_preview_loop_selection.c
                 src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
  target_include_directories(tapesister_preview_loop_tests PRIVATE third_party)
  target_link_libraries(tapesister_preview_loop_tests PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
  if(UNIX AND NOT APPLE)
    target_link_libraries(tapesister_preview_loop_tests PRIVATE rt)
  endif()
  add_test(NAME tapesister_preview_loop_tests COMMAND tapesister_preview_loop_tests)
  add_executable(tapesister_realtime_controller_tests tests/test_realtime_controller.c
                 src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
  target_include_directories(tapesister_realtime_controller_tests PRIVATE third_party)
  target_link_libraries(tapesister_realtime_controller_tests PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
  if(UNIX AND NOT APPLE)
    target_link_libraries(tapesister_realtime_controller_tests PRIVATE rt)
  endif()
  add_test(NAME tapesister_realtime_controller_tests COMMAND tapesister_realtime_controller_tests)
  add_executable(tapesister_tracker_controller_tests tests/test_tracker_controller.c
                 src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
  target_compile_definitions(tapesister_tracker_controller_tests PRIVATE TAPESISTER_LEGACY_TRACKER_FIXTURE)
  target_include_directories(tapesister_tracker_controller_tests PRIVATE third_party)
  target_link_libraries(tapesister_tracker_controller_tests PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
  if(UNIX AND NOT APPLE)
    target_link_libraries(tapesister_tracker_controller_tests PRIVATE rt)
  endif()
  add_test(NAME tapesister_tracker_controller_tests COMMAND tapesister_tracker_controller_tests)
  add_executable(tapesister_tapehead_embedded_tests tests/test_tapehead_embedded.c
    src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
  target_include_directories(tapesister_tapehead_embedded_tests PRIVATE third_party)
  target_link_libraries(tapesister_tapehead_embedded_tests PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
  if(UNIX AND NOT APPLE)
    target_link_libraries(tapesister_tapehead_embedded_tests PRIVATE rt)
  endif()
  add_test(NAME tapesister_hostile_recall_tests COMMAND tapesister_tapehead_embedded_tests --hostile-recall)
  set_tests_properties(tapesister_hostile_recall_tests PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
  add_test(NAME tapesister_tapehead_embedded_tests COMMAND tapesister_tapehead_embedded_tests)
  set_tests_properties(tapesister_tapehead_embedded_tests PROPERTIES
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/sistertracker-fixtures")
  file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/sistertracker-realtime-fixtures")
  add_test(NAME tapesister_tapehead_embedded_realtime_tests COMMAND tapesister_tapehead_embedded_tests)
  set_tests_properties(tapesister_tapehead_embedded_realtime_tests PROPERTIES
    ENVIRONMENT "TS_TEST_TRACKER_REALTIME=1"
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/sistertracker-realtime-fixtures")

  file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/mosaic-pattern-fixtures")
  add_test(NAME tapesister_mosaic_pattern_tests COMMAND tapesister_tapehead_embedded_tests)
  set_tests_properties(tapesister_mosaic_pattern_tests PROPERTIES
    ENVIRONMENT "TS_TEST_MOSAIC_PATTERNS=1"
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/mosaic-pattern-fixtures")

  add_executable(tapesister_midi_wake_tests tests/test_midi_wake.c)
  target_include_directories(tapesister_midi_wake_tests PRIVATE third_party)
  target_link_libraries(tapesister_midi_wake_tests PRIVATE tapesister_core SDL2::SDL2)
  add_test(NAME tapesister_midi_wake_tests COMMAND tapesister_midi_wake_tests)
  add_executable(tapesister_pattern_lookup_tests tests/test_pattern_lookup.c src/tape_companion.c src/tape_link.c)
  target_include_directories(tapesister_pattern_lookup_tests PRIVATE src ${TH_EMBED_ROOT})
  target_link_libraries(tapesister_pattern_lookup_tests PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
  add_test(NAME tapesister_mosaic_pattern_lookup_tests COMMAND tapesister_pattern_lookup_tests)
  add_executable(tapesister_pattern_audio_benchmark tests/benchmark_pattern_audio.c
                 src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
  target_include_directories(tapesister_pattern_audio_benchmark PRIVATE third_party)
  target_link_libraries(tapesister_pattern_audio_benchmark PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
  add_executable(tapesister_program_headroom_tests tests/benchmark_program_headroom.c
                 src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
  target_include_directories(tapesister_program_headroom_tests PRIVATE third_party)
  target_link_libraries(tapesister_program_headroom_tests PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
  add_test(NAME tapesister_routing_matrix_headroom_tests COMMAND tapesister_program_headroom_tests)
  if(UNIX AND NOT APPLE)
    target_link_libraries(tapesister_pattern_audio_benchmark PRIVATE rt)
    target_link_libraries(tapesister_program_headroom_tests PRIVATE rt)
  endif()
  set(TAPESISTER_PATTERN_REFERENCE_SOURCE "" CACHE FILEPATH "Optional original pattern backend for in-process comparisons")
  if(TAPESISTER_PATTERN_REFERENCE_SOURCE)
    add_library(tapesister_pattern_reference OBJECT ${TAPESISTER_PATTERN_REFERENCE_SOURCE})
    target_include_directories(tapesister_pattern_reference PRIVATE include src ${TH_EMBED_ROOT})
    target_link_libraries(tapesister_pattern_reference PRIVATE SDL2::SDL2)
    target_compile_definitions(tapesister_pattern_reference PRIVATE TAPEHEAD_EMBEDDED SDL_MAIN_HANDLED _DEFAULT_SOURCE
      ts_tapehead_pattern_install=ts_tapehead_pattern_install_reference)
    if(WIN32)
      target_compile_definitions(tapesister_pattern_reference PRIVATE _USE_MATH_DEFINES)
    endif()
    add_executable(tapesister_pattern_audio_compare EXCLUDE_FROM_ALL tests/benchmark_pattern_audio.c
      src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c
      $<TARGET_OBJECTS:tapesister_pattern_reference>)
    target_compile_definitions(tapesister_pattern_audio_compare PRIVATE TS_PATTERN_COMPARE)
    target_include_directories(tapesister_pattern_audio_compare PRIVATE third_party)
    target_link_libraries(tapesister_pattern_audio_compare PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
    if(MINGW)
      target_link_options(tapesister_pattern_audio_compare PRIVATE "-Wl,--stack,16777216")
    endif()
  endif()
  add_test(NAME tapesister_mosaic_pattern_audio_smoke COMMAND tapesister_pattern_audio_benchmark
           --cards 4 --total 4 --blocks 8 --edits --seek 5.125)
  add_executable(tapesister_performance_benchmark EXCLUDE_FROM_ALL tests/benchmark_performance.c
                 src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
  target_include_directories(tapesister_performance_benchmark PRIVATE third_party)
  target_link_libraries(tapesister_performance_benchmark PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
  if(UNIX AND NOT APPLE)
    target_link_libraries(tapesister_performance_benchmark PRIVATE rt)
  endif()
  add_executable(tapesister_session_log_tests tests/test_session_log.c)
  target_link_libraries(tapesister_session_log_tests PRIVATE tapesister_core SDL2::SDL2)
  add_test(NAME tapesister_session_log_tests COMMAND tapesister_session_log_tests)

  add_executable(tapesister_audio_health_tests tests/test_audio_health.c
                 src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
  target_include_directories(tapesister_audio_health_tests PRIVATE third_party)
  target_link_libraries(tapesister_audio_health_tests PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
  if(UNIX AND NOT APPLE)
    target_link_libraries(tapesister_audio_health_tests PRIVATE rt)
  endif()
  add_test(NAME tapesister_audio_health_tests COMMAND tapesister_audio_health_tests)
  add_executable(tapesister_keyboard_hold_tests tests/test_keyboard_hold.c
                 src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
  target_include_directories(tapesister_keyboard_hold_tests PRIVATE third_party)
  target_link_libraries(tapesister_keyboard_hold_tests PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
  if(UNIX AND NOT APPLE)
    target_link_libraries(tapesister_keyboard_hold_tests PRIVATE rt)
  endif()
  add_test(NAME tapesister_keyboard_hold_tests COMMAND tapesister_keyboard_hold_tests)
  add_executable(tapesister_native_waveform_tests tests/test_native_waveform_controller.c
                 src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
  target_include_directories(tapesister_native_waveform_tests PRIVATE third_party)
  target_link_libraries(tapesister_native_waveform_tests PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
  if(UNIX AND NOT APPLE)
    target_link_libraries(tapesister_native_waveform_tests PRIVATE rt)
  endif()
  add_test(NAME tapesister_native_waveform_tests COMMAND tapesister_native_waveform_tests)
endif()
add_executable(tapesister_transform_tests tests/test_transform.c)
target_link_libraries(tapesister_transform_tests PRIVATE tapesister_core)
add_test(NAME tapesister_transform_tests COMMAND tapesister_transform_tests)

add_executable(tapesister_chain_stamp_tests tests/test_chain_stamp.c)
target_link_libraries(tapesister_chain_stamp_tests PRIVATE tapesister_core)
add_test(NAME tapesister_chain_stamp_tests COMMAND tapesister_chain_stamp_tests)

add_executable(tapesister_exchange_tests tests/test_exchange.c)
target_link_libraries(tapesister_exchange_tests PRIVATE tapesister_core)
add_test(NAME tapesister_exchange_tests COMMAND tapesister_exchange_tests)

add_executable(tapesister_render_demo tests/render_demo.c)
target_link_libraries(tapesister_render_demo PRIVATE tapesister_core)

add_executable(tapesister_render_damage_tests tests/test_render_damage.c)
target_link_libraries(tapesister_render_damage_tests PRIVATE tapesister_core)
add_test(NAME tapesister_render_damage_tests COMMAND tapesister_render_damage_tests)

add_executable(tapesister_waveform_cache_tests tests/test_waveform_cache.c)
target_link_libraries(tapesister_waveform_cache_tests PRIVATE tapesister_core)
add_test(NAME tapesister_waveform_cache_tests COMMAND tapesister_waveform_cache_tests)

add_executable(tapesister_render_efficiency_tests tests/test_render_efficiency.c)
target_link_libraries(tapesister_render_efficiency_tests PRIVATE tapesister_core)
add_test(NAME tapesister_render_efficiency_tests COMMAND tapesister_render_efficiency_tests)

add_executable(tapesister_mosaic_live_benchmark EXCLUDE_FROM_ALL tests/benchmark_mosaic_live.c)
target_link_libraries(tapesister_mosaic_live_benchmark PRIVATE tapesister_core)
add_executable(tapesister_mosaic_sequence_benchmark EXCLUDE_FROM_ALL tests/benchmark_mosaic_sequence.c)
target_link_libraries(tapesister_mosaic_sequence_benchmark PRIVATE tapesister_core)
add_executable(tapesister_mosaic_benchmark EXCLUDE_FROM_ALL tests/benchmark_mosaic.c)
target_link_libraries(tapesister_mosaic_benchmark PRIVATE tapesister_core)
add_executable(tapesister_project_load_benchmark EXCLUDE_FROM_ALL tests/benchmark_project_load.c)
target_link_libraries(tapesister_project_load_benchmark PRIVATE tapesister_core)

add_executable(tapesister_loop_capture_tests tests/test_loop_capture.c)
target_link_libraries(tapesister_loop_capture_tests PRIVATE tapesister_core)
add_test(NAME tapesister_loop_capture_tests COMMAND tapesister_loop_capture_tests)
add_executable(tapesister_mosaic_tests tests/test_mosaic.c)
target_link_libraries(tapesister_mosaic_tests PRIVATE tapesister_core)
add_test(NAME tapesister_mosaic_tests COMMAND tapesister_mosaic_tests)
if(TAPESISTER_BUILD_SDL)
  add_executable(tapesister_mosaic_controller_tests tests/test_mosaic_controller.c
                 src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
  target_include_directories(tapesister_mosaic_controller_tests PRIVATE third_party)
  target_compile_definitions(tapesister_mosaic_controller_tests PRIVATE TS_VIDEO_FIXTURE="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/mandala-video.mp4")
  add_test(NAME tapesister_video_cue_controller_tests COMMAND tapesister_mosaic_controller_tests --video-cues)
  target_link_libraries(tapesister_mosaic_controller_tests PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
  if(UNIX AND NOT APPLE)
    target_link_libraries(tapesister_mosaic_controller_tests PRIVATE rt)
  endif()
  add_test(NAME tapesister_mosaic_controller_tests COMMAND tapesister_mosaic_controller_tests)
  add_test(NAME tapesister_global_escape_stop_tests COMMAND tapesister_mosaic_controller_tests --global-escape)
  add_test(NAME tapesister_mosaic_overview_tests COMMAND tapesister_mosaic_controller_tests --overview)
  add_test(NAME tapesister_mosaic_viewport_tests COMMAND tapesister_mosaic_controller_tests --viewport)
  add_test(NAME tapesister_mosaic_markers_tests COMMAND tapesister_mosaic_controller_tests --markers)
  add_test(NAME tapesister_mosaic_clipboard_tests COMMAND tapesister_mosaic_controller_tests --clipboard)
  add_test(NAME tapesister_mosaic_array_tests COMMAND tapesister_mosaic_controller_tests --array)
  add_test(NAME tapesister_mosaic_grid_pitch_tests COMMAND tapesister_mosaic_controller_tests --grid-pitch)
  add_test(NAME tapesister_mosaic_grab_tests COMMAND tapesister_mosaic_controller_tests --grab)
  add_test(NAME tapesister_mosaic_scale_tests COMMAND tapesister_mosaic_controller_tests --scale)
  add_test(NAME tapesister_mosaic_browser_tests COMMAND tapesister_mosaic_controller_tests --browser)
  add_test(NAME tapesister_mosaic_input_tests COMMAND tapesister_mosaic_controller_tests --inputs)
  add_test(NAME tapesister_mosaic_file_drop_tests COMMAND tapesister_mosaic_controller_tests --file-drop)
  set_tests_properties(tapesister_mosaic_browser_tests PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
  add_test(NAME tapesister_mosaic_handle_groups_tests COMMAND tapesister_mosaic_controller_tests --handles)
  set_tests_properties(tapesister_mosaic_handle_groups_tests PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
  add_test(NAME tapesister_mosaic_gallery_controller_tests COMMAND tapesister_mosaic_controller_tests --gallery)
  add_test(NAME tapesister_fm_directions_controller_tests COMMAND tapesister_mosaic_controller_tests --fm-directions)
  add_test(NAME tapesister_mosaic_live_controller_tests COMMAND tapesister_mosaic_controller_tests --live-loops)
  add_test(NAME tapesister_history_tests COMMAND tapesister_mosaic_controller_tests --history)
  add_test(NAME tapesister_quick_capture_tests COMMAND tapesister_mosaic_controller_tests --quick-capture)
endif()

add_executable(test_prism tests/test_prism.c)
target_link_libraries(test_prism PRIVATE tapesister_core)
add_test(NAME test_prism COMMAND test_prism)
add_executable(prism_probe EXCLUDE_FROM_ALL tests/prism_probe.c)
target_link_libraries(prism_probe PRIVATE tapesister_core)
add_executable(test_prism_zoya tests/test_prism_zoya.c)
target_link_libraries(test_prism_zoya PRIVATE tapesister_core)
add_test(NAME test_prism_zoya COMMAND test_prism_zoya)

add_executable(tapesister_tile_eq_tests tests/test_tile_eq.c)
target_link_libraries(tapesister_tile_eq_tests PRIVATE tapesister_core)
add_test(NAME tapesister_tile_eq_tests COMMAND tapesister_tile_eq_tests)

add_executable(tapesister_compressor_tests tests/test_compressor.c)
target_link_libraries(tapesister_compressor_tests PRIVATE tapesister_core)
add_test(NAME tapesister_compressor_tests COMMAND tapesister_compressor_tests)
add_executable(tapesister_master_eq_tests tests/test_master_eq.c)
target_link_libraries(tapesister_master_eq_tests PRIVATE tapesister_core)
add_test(NAME tapesister_master_eq_tests COMMAND tapesister_master_eq_tests)
add_executable(tapesister_master_eq_morph_tests tests/test_master_eq_morph.c)
target_link_libraries(tapesister_master_eq_morph_tests PRIVATE tapesister_core)
add_test(NAME tapesister_master_eq_morph_tests COMMAND tapesister_master_eq_morph_tests)
add_executable(tapesister_router_performance_tests tests/test_router_performance.c)
target_link_libraries(tapesister_router_performance_tests PRIVATE tapesister_core)
add_test(NAME tapesister_router_performance_tests COMMAND tapesister_router_performance_tests)

add_executable(tapesister_router_tests tests/test_router.c)
target_link_libraries(tapesister_router_tests PRIVATE tapesister_core)
add_test(NAME tapesister_router_tests COMMAND tapesister_router_tests)
add_executable(tapesister_insert_tests tests/test_insert.c)
target_link_libraries(tapesister_insert_tests PRIVATE tapesister_core)
add_test(NAME tapesister_insert_tests COMMAND tapesister_insert_tests)
add_executable(tapesister_autopan_tests tests/test_autopan.c)
target_link_libraries(tapesister_autopan_tests PRIVATE tapesister_core)
add_test(NAME tapesister_autopan_tests COMMAND tapesister_autopan_tests)

# These DSP/core/project fixtures keep multiple instruments/runtimes alive
# while processing or calling the real Save/Open path. Match the application's
# Windows stack reserve; MinGW's default 2 MiB is too small for these fixtures.
# Tracker fixtures also retain the 32-track score and multisample metadata
# while the project loader stages its replacement instruments.
if(MINGW)
  foreach(project_test IN ITEMS tapesister_source_route_controller_tests
                               test_sister_post_fx
                               tapesister_pattern_lookup_tests
                               tapesister_pattern_audio_benchmark
                               tapesister_program_headroom_tests
                               test_sister_source_ui
                               tapesister_realtime_controller_tests
                               tapesister_audio_health_tests
                               tapesister_tracker_controller_tests
                               tapesister_sister_tracker_tests
                               tapesister_tapehead_embedded_tests
                               tapesister_core_tests
                               tapesister_fm_directions_tests
                               tapesister_mosaic_controller_tests
                               tapesister_mosaic_gallery_tests
                               tapesister_mosaic_tests
                               test_sister_project_state
                               tapesister_sample_pages_tests
                               tapesister_project_save_tests
                               tapesister_save_codecs_tests
                               tapesister_portable_save_tests
                               tapesister_keyboard_hold_tests
                               tapesister_native_waveform_tests
                               tapesister_render_efficiency_tests
                               test_prism
                               tapesister_capture_tests
                               tapesister_midi_tests
                               tapesister_performance_tests
                               tapesister_preview_loop_tests)
    if(TARGET ${project_test})
      target_link_options(${project_test} PRIVATE "-Wl,--stack,16777216")
    endif()
  endforeach()
endif()

add_executable(tapesister_profile_tests tests/test_profile.c)
target_link_libraries(tapesister_profile_tests PRIVATE tapesister_core)
add_test(NAME tapesister_profile_tests COMMAND tapesister_profile_tests)
add_executable(tapesister_profile_matrix_tests tests/test_profile_matrix.c)
target_link_libraries(tapesister_profile_matrix_tests PRIVATE tapesister_core)
add_test(NAME tapesister_profile_matrix_tests COMMAND tapesister_profile_matrix_tests)
add_executable(tapesister_matrix_blocks_tests tests/test_matrix_blocks.c)
target_link_libraries(tapesister_matrix_blocks_tests PRIVATE tapesister_core)
add_test(NAME matrix_blocks_exact COMMAND tapesister_matrix_blocks_tests)
set_tests_properties(matrix_blocks_exact PROPERTIES TIMEOUT 120)
# Matrix controls contain value-owned nested pedalboards; keep the same
# Windows stack reserve as the other graph fixtures.
if(MINGW)
  target_link_options(tapesister_matrix_blocks_tests PRIVATE "-Wl,--stack,16777216")
endif()
add_executable(tapesister_matrix_spans_tests tests/test_matrix_spans.c)
target_link_libraries(tapesister_matrix_spans_tests PRIVATE tapesister_core)
add_test(NAME matrix_spans_exact COMMAND tapesister_matrix_spans_tests)
set_tests_properties(matrix_spans_exact PROPERTIES TIMEOUT 120)


# Several older fixtures put their setup in assert(). Release must exercise
# those checks too, while the linked production DSP stays fully optimized.
get_property(tapesister_test_targets DIRECTORY PROPERTY TESTS)
foreach(test_target IN LISTS tapesister_test_targets)
  if(TARGET ${test_target})
    if(MSVC)
      target_compile_options(${test_target} PRIVATE /UNDEBUG)
    elseif(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
      target_compile_options(${test_target} PRIVATE -UNDEBUG)
    endif()
  endif()
endforeach()

add_executable(tapesister_pedalboard_instances_tests tests/test_pedalboard_instances.c)
target_link_libraries(tapesister_pedalboard_instances_tests PRIVATE tapesister_core)
add_test(NAME tapesister_pedalboard_instances_tests COMMAND tapesister_pedalboard_instances_tests)
if(MINGW)
  target_link_options(tapesister_pedalboard_instances_tests PRIVATE "-Wl,--stack,16777216")
endif()
add_executable(tapesister_orbit_tests tests/test_orbit.c)
target_link_libraries(tapesister_orbit_tests PRIVATE tapesister_core)
add_test(NAME tapesister_orbit_tests COMMAND tapesister_orbit_tests)

add_executable(tapesister_dynamic_fx_tests tests/test_dynamic_fx.c)
target_link_libraries(tapesister_dynamic_fx_tests PRIVATE tapesister_core)
add_test(NAME tapesister_dynamic_fx_tests COMMAND tapesister_dynamic_fx_tests)
add_executable(tapesister_routing_matrix_instances_tests tests/test_routing_matrix_instances.c)
target_link_libraries(tapesister_routing_matrix_instances_tests PRIVATE tapesister_core)
add_test(NAME tapesister_routing_matrix_instances_tests COMMAND tapesister_routing_matrix_instances_tests)
add_executable(tapesister_routing_matrix_tests tests/test_routing_matrix.c)
target_link_libraries(tapesister_routing_matrix_tests PRIVATE tapesister_core)
add_test(NAME tapesister_routing_matrix_tests COMMAND tapesister_routing_matrix_tests)
if(MINGW)
  target_link_options(tapesister_routing_matrix_tests PRIVATE "-Wl,--stack,16777216")
  target_link_options(tapesister_orbit_tests PRIVATE "-Wl,--stack,16777216")
  target_link_options(tapesister_dynamic_fx_tests PRIVATE "-Wl,--stack,16777216")
  target_link_options(tapesister_routing_matrix_instances_tests PRIVATE "-Wl,--stack,16777216")
endif()

add_executable(tapesister_mandala_tests tests/test_mandala.c)
target_link_libraries(tapesister_mandala_tests PRIVATE tapesister_core)
add_test(NAME tapesister_mandala_tests COMMAND tapesister_mandala_tests)
if(TAPESISTER_BUILD_SDL)
  add_executable(tapesister_mandala_video_tests tests/test_mandala_video.c)
  target_link_libraries(tapesister_mandala_video_tests PRIVATE tapesister_core SDL2::SDL2)
  add_test(NAME tapesister_mandala_video_tests COMMAND tapesister_mandala_video_tests "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/mandala-video.mp4")
  add_executable(tapesister_mandala_queue_tests tests/test_mandala_queue.c)
  target_link_libraries(tapesister_mandala_queue_tests PRIVATE tapesister_core SDL2::SDL2)
  add_test(NAME tapesister_mandala_queue_tests COMMAND tapesister_mandala_queue_tests)
  add_executable(tapesister_mandala_controller_tests tests/test_mandala_controller.c
    src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
  target_compile_definitions(tapesister_mandala_controller_tests PRIVATE TS_VIDEO_FIXTURE="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/mandala-video.mp4")
  target_include_directories(tapesister_mandala_controller_tests PRIVATE third_party)
  target_link_libraries(tapesister_mandala_controller_tests PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
  if(UNIX AND NOT APPLE)
    target_link_libraries(tapesister_mandala_controller_tests PRIVATE rt)
  endif()
  add_dependencies(tapesister_mandala_controller_tests tapesister)
  add_test(NAME tapesister_mandala_controller_tests COMMAND tapesister_mandala_controller_tests)
  add_test(NAME tapesister_video_cue_render_tests COMMAND tapesister_mandala_controller_tests --video-cues)
endif()

add_executable(tapesister_theme_tests tests/test_theme.c)
target_link_libraries(tapesister_theme_tests PRIVATE tapesister_core)
add_test(NAME tapesister_theme_tests COMMAND tapesister_theme_tests)
if(TARGET tapesister_tapehead_embedded_tests)
  add_test(NAME tapesister_tracker_appearance_tests COMMAND tapesister_tapehead_embedded_tests --appearance)
endif()
if(TAPESISTER_BUILD_SDL)
  add_executable(tapesister_palette_window_tests tests/test_palette_window.c
    src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
  target_include_directories(tapesister_palette_window_tests PRIVATE third_party)
  target_link_libraries(tapesister_palette_window_tests PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
  if(UNIX AND NOT APPLE)
    target_link_libraries(tapesister_palette_window_tests PRIVATE rt)
  endif()
  if(MINGW)
    target_link_options(tapesister_palette_window_tests PRIVATE "-Wl,--stack,16777216")
  endif()
  add_test(NAME tapesister_palette_window_tests COMMAND tapesister_palette_window_tests)
endif()

add_executable(tapesister_transient_tests tests/test_transient.c)
target_link_libraries(tapesister_transient_tests PRIVATE tapesister_core)
add_test(NAME tapesister_transient_tests COMMAND tapesister_transient_tests)
if(MINGW)
  target_link_options(tapesister_transient_tests PRIVATE "-Wl,--stack,16777216")
endif()
if(TAPESISTER_BUILD_SDL)
  add_executable(tapesister_transient_controller_tests tests/test_transient_controller.c
    src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
  target_include_directories(tapesister_transient_controller_tests PRIVATE third_party)
  target_link_libraries(tapesister_transient_controller_tests PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
  if(UNIX AND NOT APPLE)
    target_link_libraries(tapesister_transient_controller_tests PRIVATE rt)
  endif()
  if(MINGW)
    target_link_options(tapesister_transient_controller_tests PRIVATE "-Wl,--stack,16777216")
  endif()
  add_test(NAME tapesister_transient_controller_tests COMMAND tapesister_transient_controller_tests)
endif()

if(TAPESISTER_BUILD_SDL)
  add_executable(tapesister_new_project_tests tests/test_new_project.c
    src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
  target_include_directories(tapesister_new_project_tests PRIVATE third_party)
  target_link_libraries(tapesister_new_project_tests PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
  if(UNIX AND NOT APPLE)
    target_link_libraries(tapesister_new_project_tests PRIVATE rt)
  endif()
  if(MINGW)
    target_link_options(tapesister_new_project_tests PRIVATE "-Wl,--stack,16777216")
  endif()
  add_test(NAME tapesister_new_project_tests COMMAND tapesister_new_project_tests)
  add_test(NAME tapesister_project_save_worker_tests COMMAND tapesister_new_project_tests --save-worker)
  add_test(NAME tapesister_project_save_collection_tests COMMAND tapesister_new_project_tests --collect-set)
  if(Python3_Interpreter_FOUND)
    add_test(NAME tapesister_album_workflow_tests COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_album_workflow.py" "$<TARGET_FILE:tapesister_new_project_tests>")
  else()
    add_test(NAME tapesister_album_workflow_tests COMMAND tapesister_new_project_tests --album-workflow)
  endif()
endif()

if(TAPESISTER_BUILD_SDL)
  add_executable(tapesister_pedalboard_slots_tests tests/test_pedalboard_slots.c
    src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
  target_include_directories(tapesister_pedalboard_slots_tests PRIVATE third_party)
  target_link_libraries(tapesister_pedalboard_slots_tests PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
  if(UNIX AND NOT APPLE)
    target_link_libraries(tapesister_pedalboard_slots_tests PRIVATE rt)
  endif()
  if(MINGW)
    target_link_options(tapesister_pedalboard_slots_tests PRIVATE "-Wl,--stack,16777216")
  endif()
  add_test(NAME tapesister_pedalboard_slots_tests COMMAND tapesister_pedalboard_slots_tests)
endif()

if(TAPESISTER_BUILD_SDL)
  add_executable(tapesister_offline_render_tests tests/test_offline_render.c
    src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
  target_include_directories(tapesister_offline_render_tests PRIVATE third_party)
  target_link_libraries(tapesister_offline_render_tests PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
  add_dependencies(tapesister_offline_render_tests tapesister)
  if(UNIX AND NOT APPLE)
    target_link_libraries(tapesister_offline_render_tests PRIVATE rt)
  endif()
  if(MINGW)
    target_link_options(tapesister_offline_render_tests PRIVATE "-Wl,--stack,16777216")
  endif()
  add_test(NAME tapesister_offline_render_tests COMMAND tapesister_offline_render_tests)
  set_tests_properties(tapesister_offline_render_tests PROPERTIES TIMEOUT 120)
endif()

add_executable(test_dark_matter tests/test_dark_matter.c)
target_link_libraries(test_dark_matter PRIVATE tapesister_core)
add_test(NAME test_dark_matter COMMAND test_dark_matter)
set_tests_properties(test_dark_matter PROPERTIES TIMEOUT 120)
if(TAPESISTER_BUILD_SDL)
  add_executable(tapesister_dark_matter_controller_tests tests/test_dark_matter_controller.c
    src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
  target_include_directories(tapesister_dark_matter_controller_tests PRIVATE third_party)
  target_link_libraries(tapesister_dark_matter_controller_tests PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
  if(UNIX AND NOT APPLE)
    target_link_libraries(tapesister_dark_matter_controller_tests PRIVATE rt)
  endif()
  if(WIN32)
    target_link_options(tapesister_dark_matter_controller_tests PRIVATE "-Wl,--stack,16777216")
  endif()
  add_test(NAME tapesister_dark_matter_controller_tests COMMAND tapesister_dark_matter_controller_tests)
  set_tests_properties(tapesister_dark_matter_controller_tests PROPERTIES TIMEOUT 120)
endif()

add_executable(test_ferrite tests/test_ferrite.c)
target_link_libraries(test_ferrite PRIVATE tapesister_core)
add_test(NAME test_ferrite COMMAND test_ferrite)
add_executable(test_character_filter tests/test_character_filter.c)
target_link_libraries(test_character_filter PRIVATE tapesister_core)
add_test(NAME test_character_filter COMMAND test_character_filter)
set_tests_properties(test_character_filter PROPERTIES TIMEOUT 120)
# These fixtures exercise the full project/preset codecs. Match the native
# application's reserve, as for the other multi-runtime DSP/project tests.
if(MINGW)
 target_link_options(test_sister_preset PRIVATE "-Wl,--stack,16777216")
 target_link_options(test_dark_matter PRIVATE "-Wl,--stack,16777216")
 target_link_options(test_character_filter PRIVATE "-Wl,--stack,16777216")
endif()

add_executable(tapesister_modulation_tests tests/test_modulation.c)
target_link_libraries(tapesister_modulation_tests PRIVATE tapesister_core)
if(UNIX AND NOT APPLE)
 target_compile_definitions(tapesister_modulation_tests PRIVATE TS_MOD_TEST_ALLOCATIONS)
 target_link_options(tapesister_modulation_tests PRIVATE "-Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc,--wrap=free")
endif()
add_test(NAME tapesister_modulation_tests COMMAND tapesister_modulation_tests)
if(MINGW)
 target_link_options(tapesister_modulation_tests PRIVATE "-Wl,--stack,16777216")
endif()

add_executable(tapesister_meta_fx_tests tests/test_meta_fx.c)
target_link_libraries(tapesister_meta_fx_tests PRIVATE tapesister_core)
add_test(NAME tapesister_meta_fx_tests COMMAND tapesister_meta_fx_tests)
set_tests_properties(tapesister_meta_fx_tests PROPERTIES TIMEOUT 120)
if(MINGW)
 target_link_options(tapesister_meta_fx_tests PRIVATE "-Wl,--stack,16777216")
endif()
if(TAPESISTER_BUILD_SDL)
 add_executable(tapesister_pedalboard_controller_tests tests/test_pedalboard_controller.c
   src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
 target_include_directories(tapesister_pedalboard_controller_tests PRIVATE third_party)
 target_link_libraries(tapesister_pedalboard_controller_tests PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
 if(UNIX AND NOT APPLE)
  target_link_libraries(tapesister_pedalboard_controller_tests PRIVATE rt)
 endif()
 if(WIN32)
  target_link_options(tapesister_pedalboard_controller_tests PRIVATE "-Wl,--stack,16777216")
 endif()
 add_test(NAME tapesister_pedalboard_controller_tests COMMAND tapesister_pedalboard_controller_tests)
 set_tests_properties(tapesister_pedalboard_controller_tests PROPERTIES TIMEOUT 120)
 add_executable(tapesister_meta_fx_controller_tests tests/test_meta_fx_controller.c
   src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
 target_include_directories(tapesister_meta_fx_controller_tests PRIVATE third_party)
 target_link_libraries(tapesister_meta_fx_controller_tests PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
 if(UNIX AND NOT APPLE)
  target_link_libraries(tapesister_meta_fx_controller_tests PRIVATE rt)
 endif()
 if(WIN32)
  target_link_options(tapesister_meta_fx_controller_tests PRIVATE "-Wl,--stack,16777216")
 endif()
 add_test(NAME tapesister_meta_fx_controller_tests COMMAND tapesister_meta_fx_controller_tests)
 set_tests_properties(tapesister_meta_fx_controller_tests PROPERTIES TIMEOUT 120)
 add_executable(tapesister_modulation_controller_tests tests/test_modulation_controller.c
   src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
 target_include_directories(tapesister_modulation_controller_tests PRIVATE third_party)
 target_link_libraries(tapesister_modulation_controller_tests PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
 if(UNIX AND NOT APPLE)
  target_link_libraries(tapesister_modulation_controller_tests PRIVATE rt)
 endif()
 if(WIN32)
  target_link_options(tapesister_modulation_controller_tests PRIVATE "-Wl,--stack,16777216")
 endif()
 add_test(NAME tapesister_modulation_controller_tests COMMAND tapesister_modulation_controller_tests)
 add_test(NAME tapesister_behavior_tests COMMAND tapesister_modulation_controller_tests --behavior)
 add_test(NAME tapesister_evolution_tests COMMAND tapesister_modulation_controller_tests --evolution)
 add_test(NAME tapesister_personal_tests COMMAND tapesister_modulation_controller_tests --personal)
 set_tests_properties(tapesister_modulation_controller_tests tapesister_behavior_tests PROPERTIES TIMEOUT 120)
endif()
if(TAPESISTER_BUILD_SDL)
 add_executable(tapesister_fx_canvas_controller_tests tests/test_fx_canvas_controller.c
   src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
 target_include_directories(tapesister_fx_canvas_controller_tests PRIVATE third_party)
 target_link_libraries(tapesister_fx_canvas_controller_tests PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
 if(UNIX AND NOT APPLE)
  target_link_libraries(tapesister_fx_canvas_controller_tests PRIVATE rt)
 endif()
 if(MINGW)
  target_link_options(tapesister_fx_canvas_controller_tests PRIVATE "-Wl,--stack,16777216")
 endif()
 add_test(NAME tapesister_fx_canvas_controller_tests COMMAND tapesister_fx_canvas_controller_tests)
 add_test(NAME tapesister_recall_canvas_tests COMMAND tapesister_fx_canvas_controller_tests --recall)
 set_tests_properties(tapesister_fx_canvas_controller_tests PROPERTIES TIMEOUT 120)
endif()
if(TAPESISTER_BUILD_SDL)
 add_executable(tapesister_editor_sync_tests tests/test_editor_sync.c
   src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
 target_include_directories(tapesister_editor_sync_tests PRIVATE third_party)
 target_link_libraries(tapesister_editor_sync_tests PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
 if(UNIX AND NOT APPLE)
  target_link_libraries(tapesister_editor_sync_tests PRIVATE rt)
 endif()
 if(MINGW)
  target_link_options(tapesister_editor_sync_tests PRIVATE "-Wl,--stack,16777216")
 endif()
 add_test(NAME tapesister_editor_sync_tests COMMAND tapesister_editor_sync_tests)
 set_tests_properties(tapesister_editor_sync_tests PROPERTIES TIMEOUT 120)
endif()
if(TAPESISTER_BUILD_SDL)
 add_executable(tapesister_character_filter_controller_tests tests/test_character_filter_controller.c
   src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
 target_include_directories(tapesister_character_filter_controller_tests PRIVATE third_party)
 target_link_libraries(tapesister_character_filter_controller_tests PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
 if(UNIX AND NOT APPLE)
  target_link_libraries(tapesister_character_filter_controller_tests PRIVATE rt)
 endif()
 if(WIN32)
  target_link_options(tapesister_character_filter_controller_tests PRIVATE "-Wl,--stack,16777216")
 endif()
 add_test(NAME tapesister_character_filter_controller_tests COMMAND tapesister_character_filter_controller_tests)
 set_tests_properties(tapesister_character_filter_controller_tests PROPERTIES TIMEOUT 120)
endif()

add_executable(tapesister_interface_io_tests tests/test_interface_io.c)
target_link_libraries(tapesister_interface_io_tests PRIVATE tapesister_core)
add_test(NAME tapesister_interface_io_tests COMMAND tapesister_interface_io_tests)

# Wide routes enlarge the banks/configurations retained by the native fixtures.
# Test main threads must match the application's reserve, rather than MinGW's
# 2 MiB default (a performance bank alone can exceed that). Callback threads and
# the application's existing stack settings are unchanged.
if(MINGW)
  get_property(interface_test_targets DIRECTORY PROPERTY TESTS)
  foreach(interface_test IN LISTS interface_test_targets)
    if(TARGET ${interface_test})
      target_link_options(${interface_test} PRIVATE "-Wl,--stack,16777216")
    endif()
  endforeach()
endif()

# Reproducible steady-state RMS/peak report; no audio device required.
add_executable(tapesister_fx_gain_probe EXCLUDE_FROM_ALL tools/probe_fx_gain.c)
target_link_libraries(tapesister_fx_gain_probe PRIVATE tapesister_core)
add_executable(tapesister_sunvox_patch_benchmark EXCLUDE_FROM_ALL tools/benchmark_sunvox_patch.c)
# A direct object definition resolves psynth_delay before the static library is
# searched, so this executable uses the pristine handler and identical host/DSP.
add_executable(tapesister_sunvox_patch_reference EXCLUDE_FROM_ALL tools/benchmark_sunvox_patch.c
  "${SV_ROOT}/reference/psynths_delay.cpp")
add_executable(tapesister_sunvox_echo_reference EXCLUDE_FROM_ALL tools/benchmark_sunvox_patch.c
  "${SV_ROOT}/reference/psynths_echo.cpp")
foreach(probe tapesister_sunvox_patch_benchmark tapesister_sunvox_patch_reference tapesister_sunvox_echo_reference)
  # Match the SDK even when the desktop/MIDI configuration disables extensions.
  set_target_properties(${probe} PROPERTIES CXX_EXTENSIONS ON)
  target_include_directories(${probe} PRIVATE
    $<TARGET_PROPERTY:tapesister_sunvox,INCLUDE_DIRECTORIES> "${SV_ROOT}/lib_sunvox/psynth")
  target_compile_definitions(${probe} PRIVATE $<TARGET_PROPERTY:tapesister_sunvox,COMPILE_DEFINITIONS>)
  target_link_libraries(${probe} PRIVATE tapesister_sunvox)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND (WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux"))
    target_sources(${probe} PRIVATE tools/sunvox_benchmark_seed.cpp)
    target_compile_definitions(${probe} PRIVATE TS_SUNVOX_BENCHMARK_SEED)
    target_link_options(${probe} PRIVATE "-Wl,--wrap=_Z8stime_nsv")
  endif()
  if(NOT WIN32)
    target_link_libraries(${probe} PRIVATE m)
  endif()
endforeach()

add_executable(tapesister_sunvox_realtime_tests tests/test_sunvox_realtime.c)
target_link_libraries(tapesister_sunvox_realtime_tests PRIVATE tapesister_core)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_definitions(tapesister_sunvox_realtime_tests PRIVATE TS_WRAP_ALLOCATIONS)
  target_link_options(tapesister_sunvox_realtime_tests PRIVATE
    "-Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc,--wrap=free")
endif()
add_test(NAME sunvox_realtime COMMAND tapesister_sunvox_realtime_tests)
add_executable(tapesister_sunvox_jobs_tests tests/test_sunvox_jobs.c)
target_link_libraries(tapesister_sunvox_jobs_tests PRIVATE tapesister_core)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_definitions(tapesister_sunvox_jobs_tests PRIVATE TS_WRAP_ALLOCATIONS)
  target_link_options(tapesister_sunvox_jobs_tests PRIVATE "-Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc,--wrap=free")
endif()
add_test(NAME sunvox_jobs_exact COMMAND tapesister_sunvox_jobs_tests)
set_tests_properties(sunvox_jobs_exact PROPERTIES TIMEOUT 120)
add_executable(tapesister_sunvox_delay_tests tests/test_sunvox_delay.cpp)
set_target_properties(tapesister_sunvox_delay_tests PROPERTIES CXX_EXTENSIONS ON)
target_link_libraries(tapesister_sunvox_delay_tests PRIVATE tapesister_sunvox)
target_include_directories(tapesister_sunvox_delay_tests PRIVATE
  $<TARGET_PROPERTY:tapesister_sunvox,INCLUDE_DIRECTORIES> "${SV_ROOT}" "${SV_ROOT}/lib_sunvox/psynth")
target_compile_definitions(tapesister_sunvox_delay_tests PRIVATE
  $<TARGET_PROPERTY:tapesister_sunvox,COMPILE_DEFINITIONS>)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(tapesister_sunvox_delay_tests PRIVATE -Wno-multichar)
endif()
add_test(NAME sunvox_delay_exact COMMAND tapesister_sunvox_delay_tests)
set_tests_properties(sunvox_delay_exact PROPERTIES TIMEOUT 120)
add_executable(tapesister_sunvox_echo_tests tests/test_sunvox_echo.cpp)
set_target_properties(tapesister_sunvox_echo_tests PROPERTIES CXX_EXTENSIONS ON)
target_link_libraries(tapesister_sunvox_echo_tests PRIVATE tapesister_sunvox)
target_include_directories(tapesister_sunvox_echo_tests PRIVATE
  $<TARGET_PROPERTY:tapesister_sunvox,INCLUDE_DIRECTORIES> "${SV_ROOT}" "${SV_ROOT}/lib_sunvox/psynth")
target_compile_definitions(tapesister_sunvox_echo_tests PRIVATE $<TARGET_PROPERTY:tapesister_sunvox,COMPILE_DEFINITIONS>)
add_test(NAME sunvox_echo_exact COMMAND tapesister_sunvox_echo_tests)
set_tests_properties(sunvox_echo_exact PROPERTIES TIMEOUT 120)
add_executable(tapesister_fx_silence_tests tests/test_fx_silence.c)
target_link_libraries(tapesister_fx_silence_tests PRIVATE tapesister_core)
add_test(NAME fx_silence_exact COMMAND tapesister_fx_silence_tests)
set_tests_properties(fx_silence_exact PROPERTIES TIMEOUT 120)
add_executable(tapesister_sunvox_tests tests/test_sunvox.c)
target_link_libraries(tapesister_sunvox_tests PRIVATE tapesister_core)
add_test(NAME sunvox_fx COMMAND tapesister_sunvox_tests)
add_test(NAME sunvox_project_write COMMAND tapesister_sunvox_tests write)
add_test(NAME sunvox_project_read COMMAND tapesister_sunvox_tests read)
set_tests_properties(sunvox_project_write PROPERTIES FIXTURES_SETUP sunvox_project)
set_tests_properties(sunvox_project_read PROPERTIES FIXTURES_REQUIRED sunvox_project)
set_tests_properties(sunvox_fx sunvox_project_write sunvox_project_read PROPERTIES RESOURCE_LOCK sunvox_files TIMEOUT 120)
if(MINGW)
  target_link_options(tapesister_sunvox_tests PRIVATE "-Wl,--stack,16777216")
endif()
if(TAPESISTER_BUILD_SDL)
  add_custom_command(TARGET tapesister POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:tapesister>/licenses/sunvox"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/third_party/sunvox/licenses" "$<TARGET_FILE_DIR:tapesister>/licenses/sunvox"
    COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/third_party/sunvox/LICENSE" "${CMAKE_CURRENT_SOURCE_DIR}/third_party/sunvox/PROVENANCE.md" "$<TARGET_FILE_DIR:tapesister>/licenses/sunvox"
    COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md" "$<TARGET_FILE_DIR:tapesister>/licenses/")
endif()

if(TAPESISTER_BUILD_SDL)
  add_executable(tapesister_credits_tests tests/test_credits.c
    src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
  target_include_directories(tapesister_credits_tests PRIVATE third_party)
  target_link_libraries(tapesister_credits_tests PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
  if(UNIX AND NOT APPLE)
    target_link_libraries(tapesister_credits_tests PRIVATE rt)
  endif()
  if(MINGW)
    target_link_options(tapesister_credits_tests PRIVATE "-Wl,--stack,16777216")
  endif()
  add_test(NAME tapesister_credits_tests COMMAND tapesister_credits_tests)
  set_tests_properties(tapesister_credits_tests PROPERTIES
    TIMEOUT 60 WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
endif()

add_executable(tapesister_spectral_tests tests/test_spectral.c)
target_link_libraries(tapesister_spectral_tests PRIVATE tapesister_core)
add_test(NAME tapesister_spectral_tests COMMAND tapesister_spectral_tests)

add_executable(tapesister_recall_audio_tests tests/test_recall_audio.c)
target_link_libraries(tapesister_recall_audio_tests PRIVATE tapesister_core)
add_test(NAME tapesister_recall_audio_tests COMMAND tapesister_recall_audio_tests)

if(TAPESISTER_BUILD_SDL)
  function(ts_add_game_host target entry)
    add_executable(${target} ${entry}
      src/tape_link.c src/tape_companion.c src/ts_startup_diag.c src/ts_midi_input.c)
    target_include_directories(${target} PRIVATE third_party)
    target_link_libraries(${target} PRIVATE tapesister_core tapesister_tapehead SDL2::SDL2)
    if(UNIX AND NOT APPLE)
      target_link_libraries(${target} PRIVATE rt)
    endif()
    if(MINGW)
      target_link_options(${target} PRIVATE "-Wl,--stack,16777216")
    endif()
    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
      target_compile_options(${target} PRIVATE -O1)
    endif()
  endfunction()
  ts_add_game_host(tapesister_counterweight_tests tests/test_counterweight.c)
  # Include this F11 performance instrument in the native release test filter.
  add_test(NAME tapesister_counterweight_performance_tests COMMAND tapesister_counterweight_tests)
  add_test(NAME tapesister_counterweight_branch_performance_tests COMMAND tapesister_counterweight_tests --branch)
  add_test(NAME tapesister_counterweight_echo_performance_tests COMMAND tapesister_counterweight_tests --echo)
  set_tests_properties(tapesister_counterweight_performance_tests tapesister_counterweight_branch_performance_tests
    tapesister_counterweight_echo_performance_tests
    PROPERTIES TIMEOUT 60 RESOURCE_LOCK counterweight_capture
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
endif()

if(TAPESISTER_BUILD_SDL)
  ts_add_game_host(counterweight src/counterweight_main.c)
  set_target_properties(counterweight PROPERTIES OUTPUT_NAME Counterweight
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/games")
  file(GLOB board_art CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/counterweight-*.png")
  add_custom_command(TARGET counterweight POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:counterweight>/assets"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${board_art} "$<TARGET_FILE_DIR:counterweight>/assets"
    VERBATIM)
  install(TARGETS counterweight RUNTIME DESTINATION . COMPONENT Counterweight EXCLUDE_FROM_ALL)
  install(FILES ${board_art} DESTINATION assets COMPONENT Counterweight EXCLUDE_FROM_ALL)
  add_test(NAME counterweight_standalone_performance_tests COMMAND counterweight --smoke)
  set_tests_properties(counterweight_standalone_performance_tests PROPERTIES
    TIMEOUT 60 WORKING_DIRECTORY "$<TARGET_FILE_DIR:counterweight>")
endif()

# Counterweight lives outside the editor's runtime search directory. Keep it
# runnable from Explorer and on an installation without the editor present.
if(TARGET counterweight)
  set(board_dlls ${TAPESISTER_WINDOWS_RUNTIME_DLLS})
  if(TAPESISTER_BUNDLE_VIDEO)
    if(WIN32)
      foreach(lib IN LISTS ts_video_libraries)
        list(APPEND board_dlls "$<TARGET_FILE:${lib}>")
      endforeach()
    else()
      if(APPLE)
        set_target_properties(counterweight PROPERTIES INSTALL_RPATH "@loader_path/video/lib")
      else()
        set_target_properties(counterweight PROPERTIES INSTALL_RPATH "$ORIGIN/video/lib")
      endif()
      install(DIRECTORY "${ts_video_prefix}/lib/" DESTINATION video/lib
        COMPONENT Counterweight EXCLUDE_FROM_ALL FILES_MATCHING
        PATTERN "*.so*" PATTERN "*.dylib")
    endif()
    install(DIRECTORY "${CMAKE_BINARY_DIR}/licenses/ffmpeg" DESTINATION licenses
      COMPONENT Counterweight EXCLUDE_FROM_ALL)
  endif()
  if(board_dlls)
    add_custom_command(TARGET counterweight POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different ${board_dlls}
        "$<TARGET_FILE_DIR:counterweight>" VERBATIM)
    install(FILES ${board_dlls} DESTINATION . COMPONENT Counterweight EXCLUDE_FROM_ALL)
  endif()
endif()

if(TAPESISTER_BUILD_SDL)
  target_sources(tapesister_core PRIVATE src/low_market.c)
  add_executable(low_market src/market_main.c src/low_market.c)
  add_executable(low_market_tests tests/test_market.c)
  foreach(target low_market low_market_tests)
    target_compile_definitions(${target} PRIVATE MARKET_OWN_PNG=1 TS_PERFORMANCE_WRITE_ONLY=1)
    target_sources(${target} PRIVATE src/ts_spatial_encoder.c src/ts_performance_recorder.c)
    target_include_directories(${target} PRIVATE include)
    target_link_libraries(${target} PRIVATE SDL2::SDL2 m)
    if(MINGW)
      add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${TAPESISTER_WINDOWS_RUNTIME_DLLS}
          "$<TARGET_FILE_DIR:${target}>" VERBATIM)
    endif()
  endforeach()
  set_target_properties(low_market PROPERTIES OUTPUT_NAME Sestra
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/games")
  set(market_art)
  foreach(file counterweight-elements counterweight-zoya counterweight-pieces low-market-walk low-market-walls low-market-surface low-market-sky low-market-crowd low-market-residents low-market-rooms low-market-east)
    list(APPEND market_art "${CMAKE_CURRENT_SOURCE_DIR}/assets/${file}.png")
  endforeach()
  foreach(target low_market tapesister)
    add_custom_command(TARGET ${target} POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${target}>/assets"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different ${market_art} "$<TARGET_FILE_DIR:${target}>/assets"
      VERBATIM)
  endforeach()
  install(FILES ${market_art} DESTINATION assets COMPONENT LowMarket EXCLUDE_FROM_ALL)
  install(TARGETS low_market RUNTIME DESTINATION . COMPONENT LowMarket EXCLUDE_FROM_ALL)
  if(MINGW)
    install(FILES ${TAPESISTER_WINDOWS_RUNTIME_DLLS} DESTINATION . COMPONENT LowMarket EXCLUDE_FROM_ALL)
  endif()
  add_dependencies(low_market_tests low_market)
  add_test(NAME low_market_performance_tests COMMAND low_market_tests)
  set_tests_properties(low_market_performance_tests PROPERTIES TIMEOUT 60 WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
endif()

project(melonDS-android-frontend)

cmake_minimum_required(VERSION 3.4.1)

add_compile_definitions(MELONDS_GL_HEADER=<GLES3/gl32.h>)
add_compile_definitions(EGL_EGLEXT_PROTOTYPES)

set(CORE-LIB ../melonDS-android-lib)
add_subdirectory(${CORE-LIB} ./melonDS-android-lib)
include_directories(${CORE-LIB}/src/android)

# The core is a pinned submodule. Two of its OpenGL files are built from this project's
# copies instead, which add pack textures, redrawn letters and OpenGL ES 3.1.
get_target_property(core_sources core SOURCES)
list(REMOVE_ITEM core_sources GPU3D_OpenGL.cpp GPU_OpenGL.cpp)
set_property(TARGET core PROPERTY SOURCES ${core_sources})
set(RENDERER ${CMAKE_CURRENT_SOURCE_DIR}/src/main/cpp/renderer)
target_sources(core PRIVATE
        ${RENDERER}/GPU3D_OpenGL.cpp
        ${RENDERER}/GPU_OpenGL.cpp
        ${RENDERER}/GlCompat.cpp
        ${RENDERER}/GlyphFinder.cpp
        ${RENDERER}/PackCompositor.cpp
        ${RENDERER}/TexturePack.cpp
        ${RENDERER}/TextureReplacer.cpp
        ${RENDERER}/ViewShape.cpp
        ${RENDERER}/Widescreen.cpp
)
target_include_directories(core PRIVATE ${CORE-LIB}/src)

# Widescreen has to see every polygon, vblank and finished frame. These core files are built from a
# copy with a few added lines. Each line follows a text that must occur exactly once, so a changed
# core stops the build here instead of silently losing the line.
function(add_line_after code text line)
    string(FIND "${${code}}" "${text}" first)
    string(FIND "${${code}}" "${text}" last REVERSE)
    if(first EQUAL -1 OR NOT first EQUAL last)
        message(FATAL_ERROR "The core has changed. This must occur exactly once: ${text}")
    endif()
    string(REPLACE "${text}" "${text}\n${line}" result "${${code}}")
    set(${code} "${result}" PARENT_SCOPE)
endfunction()

function(use_extended_copy target folder file code)
    get_target_property(sources ${target} SOURCES)
    list(REMOVE_ITEM sources ${file})
    set_property(TARGET ${target} PROPERTY SOURCES ${sources})
    get_filename_component(name ${file} NAME)
    set(copy ${CMAKE_CURRENT_BINARY_DIR}/extended/${name})
    file(CONFIGURE OUTPUT ${copy} CONTENT "#include \"${RENDERER}/Widescreen.h\"\n${code}" @ONLY)
    target_sources(${target} PRIVATE ${copy})
    get_filename_component(original ${CORE-LIB}/${folder}/${file} ABSOLUTE)
    get_filename_component(headers ${original} DIRECTORY)
    target_include_directories(${target} PRIVATE ${headers})
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${original})
endfunction()

file(READ ${CORE-LIB}/src/GPU3D.cpp geometry)
string(REPLACE "\r\n" "\n" geometry "${geometry}")
add_line_after(geometry "    Polygon* poly = &CurPolygonRAM[NumPolygons++];"
        "    Twinleaf::Widescreen::OnPolygon(ProjMatrix, Viewport);")
add_line_after(geometry "void GPU3D::VBlank() noexcept\n{"
        "    Twinleaf::Widescreen::OnVBlank(NDS, GeometryEnabled && FlushRequest);")
use_extended_copy(core src GPU3D.cpp "${geometry}")

file(READ ${CORE-LIB}/src/android/renderer/FrameQueue.cpp frames)
string(REPLACE "\r\n" "\n" frames "${frames}")
add_line_after(frames "void FrameQueue::pushRenderedFrame(Frame* frame)\n{"
        "    Twinleaf::Widescreen::OnFrame(frame);")
use_extended_copy(melonDS-lib src/android renderer/FrameQueue.cpp "${frames}")

add_library(
        melonDS-android-frontend

        SHARED

        src/main/cpp/AndroidMelonEventMessenger.cpp
        src/main/cpp/EmulatorMessageQueueJNI.cpp
        src/main/cpp/MelonDSAndroidJNI.cpp
        src/main/cpp/MelonDSAndroidConfiguration.cpp
        src/main/cpp/MelonDSAndroidInterface.cpp
        src/main/cpp/MelonDSNandJNI.cpp
        src/main/cpp/PackJNI.cpp
        src/main/cpp/NativeGlContext.cpp
        src/main/cpp/UriFileHandler.cpp
        src/main/cpp/JniEnvHandler.cpp
        src/main/cpp/MelonDSAndroidCameraHandler.cpp
        src/main/cpp/RetroAchievementsMapper.cpp
        src/main/cpp/RomIconBuilder.cpp
        src/main/cpp/performancehint/NdkPerformanceHintManager.cpp
        src/main/cpp/performancehint/JniPerformanceHintManager.cpp
        src/main/cpp/performancehint/PerformanceHintManagerFactory.cpp
        src/main/cpp/performancehint/ThreadSafePerformanceHintSession.cpp
)

target_link_libraries(melonDS-android-frontend melonDS-lib jnigraphics)
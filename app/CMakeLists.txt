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
        ${RENDERER}/Alphabet.cpp
        ${RENDERER}/GameFonts.cpp
        ${RENDERER}/GameLetters.cpp
        ${RENDERER}/GlyphFinder.cpp
        ${RENDERER}/LetterPen.cpp
        ${RENDERER}/PackCompositor.cpp
        ${RENDERER}/ScreenLetters.cpp
        ${RENDERER}/SeenTextures.cpp
        ${RENDERER}/SmoothLetters.cpp
        ${RENDERER}/SoftPen.cpp
        ${RENDERER}/TypefacePen.cpp
        ${RENDERER}/SideCompositor.cpp
        ${RENDERER}/SideLines.cpp
        ${RENDERER}/SceneLight.cpp
        ${RENDERER}/SunView.cpp
        ${RENDERER}/SurfaceBorders.cpp
        ${RENDERER}/TextureFilter.cpp
        ${RENDERER}/TexturePack.cpp
        ${RENDERER}/TextureReplacer.cpp
        ${RENDERER}/ViewDepth.cpp
        ${RENDERER}/ViewSamples.cpp
        ${RENDERER}/ViewShape.cpp
        ${RENDERER}/WideGeometry.cpp
        ${RENDERER}/WideView.cpp
        ${RENDERER}/Widescreen.cpp
)
target_include_directories(core PRIVATE ${CORE-LIB}/src)
# These work on every pixel of a texture or on every polygon, so they get more optimization than the rest.
set_source_files_properties(${RENDERER}/LetterPen.cpp ${RENDERER}/SoftPen.cpp ${RENDERER}/TextureFilter.cpp ${RENDERER}/TypefacePen.cpp TARGET_DIRECTORY core PROPERTIES COMPILE_OPTIONS "-O3;-ffast-math")
set_source_files_properties(${RENDERER}/GlyphFinder.cpp ${RENDERER}/SurfaceBorders.cpp ${RENDERER}/TextureReplacer.cpp ${RENDERER}/SunView.cpp ${RENDERER}/ViewDepth.cpp ${RENDERER}/ViewSamples.cpp TARGET_DIRECTORY core PROPERTIES COMPILE_OPTIONS "-O3")

# Widescreen has to see every polygon, vblank and finished frame. A wide view also moves the cut at
# the border and has to know where a window of the DS hides the 3D layer. The sun needs what the DS
# leaves out of a frame, and how the camera stands. These core files are built from a copy with a few
# added lines. Each addition follows a text that must occur exactly once, so a changed core stops the
# build here instead of silently losing it.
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
    file(CONFIGURE OUTPUT ${copy} CONTENT
            "#include \"${RENDERER}/SmoothLetters.h\"\n#include \"${RENDERER}/SunView.h\"\n#include \"${RENDERER}/Widescreen.h\"\n#include \"${RENDERER}/WideView.h\"\n${code}" @ONLY)
    target_sources(${target} PRIVATE ${copy})
    get_filename_component(original ${CORE-LIB}/${folder}/${file} ABSOLUTE)
    get_filename_component(headers ${original} DIRECTORY)
    target_include_directories(${target} PRIVATE ${headers})
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${original})
endfunction()

file(READ ${CORE-LIB}/src/GPU3D.cpp geometry)
string(REPLACE "\r\n" "\n" geometry "${geometry}")
add_line_after(geometry "    Polygon* poly = &CurPolygonRAM[NumPolygons++];"
        "    Twinleaf::Widescreen::OnPolygon(ProjMatrix, Viewport);
    Twinleaf::SunView::OnPolygon(int(poly - &PolygonRAM[0]), ClipMatrix);
    if (Twinleaf::WideView::OnPolygon(NumPolygons - 1, clippedvertices, nverts, clipstart))
    {
        // The game must not be slower for what the DS would have dropped.
        PolygonPipeline = 8;
        VertexSlotCounter = 1;
        VertexSlotsFree = 0b11110;
    }")
add_line_after(geometry "void GPU3D::VBlank() noexcept\n{"
        "    Twinleaf::SmoothLetters::OnVBlank(NDS);
    Twinleaf::Widescreen::OnVBlank(NDS, GeometryEnabled && FlushRequest);
    Twinleaf::WideView::OnVBlank(*this, GeometryEnabled && FlushRequest);
    if (GeometryEnabled && FlushRequest) Twinleaf::SunView::OnFrame();")
add_line_after(geometry "    // the normalization part is a wild guess"
        "    Twinleaf::SunView::OnSurface(TempVertexBuffer, nverts, CurPolygonAttr, TexParam, TexPalette, Viewport);")
add_line_after(geometry "    // X clipping"
        "    const Twinleaf::WideView::Cut cut(vertices, nverts, attribs, gpu.Viewport);")
add_line_after(geometry "    // clipping\n"
        "    Twinleaf::WideView::OnCorners(*this, NDS.GPU, clippedvertices, nverts, clipstart);")
add_line_after(geometry "    // reject the polygon if it's not going to fit in polygon/vertex RAM"
        "    if (!Twinleaf::WideView::Keep(clippedvertices, nverts, clipstart))
    {
        LastStripPolygon = NULL;
        return;
    }")
add_line_after(geometry "            vtx->HiresPosition[0] = posX & 0x1FFF;"
        "            Twinleaf::WideView::Place(*vtx, Viewport);")
use_extended_copy(core src GPU3D.cpp "${geometry}")

file(READ ${CORE-LIB}/src/GPU2D_Soft.cpp layers)
string(REPLACE "\r\n" "\n" layers "${layers}")
add_line_after(layers "                    BGOBJLine[512+i] = 0x07000000;"
        "                    // SidePixel::Windowed: the 3D layer is on, but a window hides it here.
                    if ((CurUnit->DispCnt & 0x0108) == 0x0108 && !(WindowMask[i] & 0x01))
                        BGOBJLine[512+i] |= 0x20000000;")
use_extended_copy(core src GPU2D_Soft.cpp "${layers}")

file(READ ${CORE-LIB}/src/android/renderer/FrameQueue.cpp frames)
string(REPLACE "\r\n" "\n" frames "${frames}")
add_line_after(frames "void FrameQueue::pushRenderedFrame(Frame* frame)\n{"
        "    Twinleaf::Widescreen::OnFrame(frame);
    Twinleaf::WideView::OnFrame(frame);")
add_line_after(frames "void FrameQueue::validateRenderFrame(Frame* frame, int requiredWidth, int requiredHeight)\n{"
        "    requiredWidth = Twinleaf::WideView::OnFrameStart(requiredWidth);")
use_extended_copy(melonDS-lib src/android renderer/FrameQueue.cpp "${frames}")

file(READ ${CORE-LIB}/src/android/renderer/ScreenshotRenderer.cpp thumbnails)
string(REPLACE "\r\n" "\n" thumbnails "${thumbnails}")
add_line_after(thumbnails "        glViewport(0, 0, SCREENSHOT_WIDTH, SCREENSHOT_HEIGHT);"
        "        // Leave out the sides of a wide view.
        if (renderFrame->width * SCREENSHOT_HEIGHT > renderFrame->height * SCREENSHOT_WIDTH)
        {
            using namespace Twinleaf::WideGeometry;
            glViewport(-Side, 0, Width, SCREENSHOT_HEIGHT);
        }")
use_extended_copy(melonDS-lib src/android renderer/ScreenshotRenderer.cpp "${thumbnails}")

add_library(
        melonDS-android-frontend

        SHARED

        src/main/cpp/AndroidMelonEventMessenger.cpp
        src/main/cpp/EmulatorMessageQueueJNI.cpp
        src/main/cpp/MelonDSAndroidJNI.cpp
        src/main/cpp/MelonDSAndroidConfiguration.cpp
        src/main/cpp/LetterOutlines.cpp
        src/main/cpp/MelonDSAndroidInterface.cpp
        src/main/cpp/MelonDSNandJNI.cpp
        src/main/cpp/PackJNI.cpp
        src/main/cpp/SeenTexturesJNI.cpp
        src/main/cpp/NativeGlContext.cpp
        src/main/cpp/UriFileHandler.cpp
        src/main/cpp/JniEnvHandler.cpp
        src/main/cpp/MelonDSAndroidCameraHandler.cpp
        src/main/cpp/RetroAchievementsMapper.cpp
        src/main/cpp/RomIconBuilder.cpp
        src/main/cpp/StateFit.cpp
        src/main/cpp/performancehint/NdkPerformanceHintManager.cpp
        src/main/cpp/performancehint/JniPerformanceHintManager.cpp
        src/main/cpp/performancehint/PerformanceHintManagerFactory.cpp
        src/main/cpp/performancehint/ThreadSafePerformanceHintSession.cpp
)

target_link_libraries(melonDS-android-frontend melonDS-lib jnigraphics)
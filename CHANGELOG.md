# ImmVision Changelog

## Unreleased

**Fixes:**
- In a light theme, the colormaps' names are readable: they take the color of the text, and the selected one is amber. They were pale gray, and the selected one yellow, on a white panel.

## v1.93.100 (2026-12-01)

Ships with [Dear ImGui Bundle v1.93.100](https://github.com/pthom/imgui_bundle/releases/tag/v1.93.100). The release page: [v1.93.100](https://github.com/pthom/immvision/releases/tag/v1.93.100).

**Breaking changes:**
- **ImmVision never links OpenCV anymore**, and does not look for it at configure time. The `cv::` conversions are now header-only, and opting in is a choice of the application: define `IMMVISION_HAS_OPENCV` and link OpenCV in your own target:
  ```cmake
  find_package(OpenCV REQUIRED)
  target_compile_definitions(my_app PRIVATE IMMVISION_HAS_OPENCV)
  target_link_libraries(my_app PRIVATE opencv_core)
  ```
- `IMMVISION_FETCH_OPENCV` is now only a convenience that provides a minimal OpenCV to `find_package(OpenCV)`: it does not enable `cv::Mat` interop by itself.
- New option `IMMVISION_BUILD_OPENCV_DEMOS` (OFF): builds the demos and the test that require OpenCV.
- `IMMVISION_FETCH_OPENCV` on Windows: always builds a minimal static OpenCV from source (needs `bash`, provided by Git for Windows). The precompiled OpenCV 4.10 pack (`opencv_world.dll`) is not used anymore: it is not compatible with Visual Studio 2026. `IMMVISION_OPENCV_WORLD_DLL` is removed.
- The single-file version (`src_all_in_one`) is removed. Build from `src/` with CMake.

**New features:**
- **Interpolation modes:** `ImageParams::InterpolationMode` chooses how an image is sampled, also from the image's options. `Adaptive` (the default) depends on the zoom, `Nearest` keeps sharp pixels at every zoom, `Linear` is smooth at every zoom. By Hoanh Le @hoanhle ([#16](https://github.com/pthom/immvision/pull/16)).
- **Draw over an image:** `ImageParams::ImageToScreen()` and `ImageScreenTopLeft` give where to draw with the window's draw list, at the current zoom and pan.
- **A negative display size** is the remaining space of the window, as Dear ImGui's item widths. `(-1, 0)` takes the window's width, and the height from the aspect ratio.
- **Linked zoom:** a new image that shares a `ZoomKey` with a displayed image starts at its zoom.
- **A pinch on a touch screen:** with Hello ImGui, a pinch zooms the image around the fingers, and two fingers moved together pan it (from ImGuiTouch, which Hello ImGui brings).
- **A finger's drag on a touch screen:** with Hello ImGui (when its `hello_imgui` target exists before ImmVision's), an image that pans takes a finger's drag at once, instead of after a hold, and a swipe that starts on it pans the image instead of scrolling the page (`HelloImGui::SetItemTakesTouchDrags()`). Without Hello ImGui, nothing changes.
- **Phones:** the inspector fits a narrow screen (the image takes the width, its options open from its button), and a narrow image keeps its toolbar inside its width.

**Changes:**
- **RGB is the default color order:** calling `UseRgbColorOrder()` at startup is not required anymore. Images in BGR order (OpenCV) still need `UseBgrColorOrder()` (Python: `immvision.use_bgr_color_order()`).
- **The mouse wheel in a page that scrolls:** the image zooms only when it holds the wheel, not while Dear ImGui keeps scrolling the window under it. A page scrolled with the wheel no longer stops on an image that passes under the mouse. A trackpad's zoom keeps zooming the image in a window that can scroll sideways.
- **An image whose pan is off** (`PanWithMouse = false`) zooms with the wheel again, and a double click on it adds a watched pixel again. A press on it still goes to what is under it: in a node editor, a drag on it moves its node, a click selects the node.
- **The layout no longer depends on the pan:** an image took a few pixels more height with pan off (its resize corner was an extra line). What follows an image no longer moves when its pan is turned on or off.
- **A zoomed-out image is smooth again:** with Dear ImGui 1.93 and its OpenGL backends (`DrawCallback_SetSamplerFromTex`), it is sampled with its mipmaps (trilinear filtering), and so are the inspector's thumbnails. Since Dear ImGui 1.92.8, the backend's sampler, which has no mipmaps, showed fine detail with moiré.
- **The resize corner** follows the mouse exactly, in a zoomed node editor too, and keeps the image above a minimum size.
- **Light themes:** the icons take the color of the text. They were white, invisible on a light button.
- **Watched pixels** show their index only when there are two of them or more.

**Fixes:**
- **`Inspector_AddImage()` before the app runs:** it may be called before any OpenGL context exists, e.g. at the start of a script. It crashed. The image's texture is made at the next `Inspector_Show()`.
- Colormaps work again. They broke when OpenCV became optional.
- The zoom of linked images stays in sync.
- A NaN pixel shows as the minimum of the scale. It read out of bounds as a colormap's index.
- An image dragged fully outside its view no longer bleeds its texture.
- The paper background and the resize corner stay inside the image (a dotted line overflowed at the right and bottom).
- The pixel values are more legible over the image.
- `ImageParamsFromJson()`: a missing key in the zoom matrix, or an int out of range, throws `out_of_range`, as the other missing keys do.
- The inspector skips an empty image.
- Dear ImGui 1.93: the magnifier's plus, minus and 1 are centered again.
- Dear ImGui 1.92.8: the border of the inspector's selected thumbnail keeps its thickness (`AddRect()` swapped its last two arguments).
- A Windows build fix.

## v1.92.601 (2026-03-17) — OpenCV is now optional / GPU rendering + DrawList annotations

**Breaking changes:**
- **OpenCV is no longer required.** ImmVision now works fully without OpenCV. When OpenCV is available, `cv::Mat` can still be passed to any ImmVision function via implicit zero-copy conversion (behind `IMMVISION_HAS_OPENCV`).
- **ImmDebug API changed:** `ImmDebug(image, ..., isColorOrderBGR)` replaced by `ImmDebug()` (assumes RGB) and `ImmDebugBgr()` (for BGR/OpenCV images). Python: `immdebug()` + `immdebug_bgr()`.
- **ImmDebug Python binary format changed** (incompatible with previous `immdebug` PyPI package). Update both client and viewer together.
- **`ImageBuffer` replaces `cv::Mat`** in all public C++ APIs. Lightweight container with `void* data`, width, height, channels, depth, stride. Supports zero-copy wrapping from any image source.

**New features:**
- `ImageBuffer` constructor from raw pointer: `ImageBuffer(data, w, h, ch)` — works with stb_image, SDL, custom buffers, etc.
- `ImRead()` — built-in image reader using stb_image (no OpenCV needed)
- Colormaps now work on all single-channel images (was float-only)
- Multithreaded pixel processing (warp/resize, colormap, RGBA conversion, alpha blending) using `hardware_concurrency()-1` threads. Sequential fallback on Emscripten.
- Custom geometric types (`Point`, `Point2d`, `Size`, `Matrix33d`) with optional bidirectional `cv::` conversions
- Python bindings use a new `ImageBuffer ↔ numpy` type caster (replaces cvnp_nano)
- iOS and Android support (fixed GL include paths)

**Removed:**
- cvnp and cvnp_nano submodules (replaced by built-in type caster)
- OpenCV prebuild step from wheel CI (wheels are ~16% smaller, ~6 min faster to build)

**Internal:**
- All ~450 internal `cv::` references replaced with ImmVision types
- `cv::imwrite` replaced by stb_image_write (PNG/JPG/BMP/TGA/HDR)
- Drawing primitives (lines, ellipses, text) reimplemented with bitmap font + Bresenham algorithms
- Zoom/pan warp reimplemented with custom nearest/bilinear/area interpolation
- Color conversion, image statistics, alpha blending reimplemented without OpenCV
- 27 C++ unit tests + 54 Python unit tests, both passing with and without OpenCV

**Rendering pipeline rewritten:**
- **GPU-based zoom/pan**: Image is uploaded to GPU texture once (with mipmaps), pan/zoom handled via UV coordinates. No more per-frame CPU warp.
- **Texture filtering**: `GL_NEAREST` (zoom ≥ 12x), `GL_LINEAR` (1x–12x), `GL_LINEAR_MIPMAP_LINEAR` (< 1x, for high-quality downsampling)
- **DrawList annotations**: Grid lines, pixel values, and watched pixel markers drawn via ImGui DrawList in screen space (instead of onto the image buffer)
- **DrawList backgrounds**: School paper and alpha checkerboard patterns drawn via DrawList (no longer composited into texture)
- **DrawList icons**: Zoom/adjust buttons drawn via DrawList (no more icon texture generation)
- **~900 lines removed**: Bresenham drawing, bitmap font, CPU interpolation code, icon texture cache

**Inspector redesign:**
- Horizontal filmstrip with scrolling replaces vertical listbox
- Adjustable thumbnail size via vertical slider
- Delete button appears on hover (DrawList circle + x)


## v1.0.0 – v1.92.600

ImmVision was originally built on top of OpenCV. It provided an immediate-mode image viewer widget for Dear ImGui with zoom, pan, pixel inspection, colormaps, and linked views. Available as part of [Dear ImGui Bundle](https://github.com/pthom/imgui_bundle) for both C++ and Python.

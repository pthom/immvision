![CppLib](https://github.com/pthom/immvision/workflows/CppLib/badge.svg)

# ImmVision

An image viewer and debugger for [Dear ImGui](https://github.com/ocornut/imgui), in C++ and Python.

<!-- VIDEO: drag the .mp4 here in GitHub's web editor: it becomes a user-attachments URL that plays inline. -->

ImmVision provides:

- **the ImmVision widget**: an image viewer for your Dear ImGui app
- **ImmDebug**: a standalone viewer, to which any C++ or Python program sends its images in one line

[Try it online](https://imgui-bundle.pages.dev/explorer/demo_immvision_launcher), in your browser.

## The widget

![A photo, a view zoomed down to its pixel values, and its edges under a colormap](doc/widget.jpg)

### Features

- Zoom down to the pixel values, with the mouse wheel. Pan by dragging.
- Any dense image: 1 to 4 channels, from `uint8` to `float64`.
- Colormaps for single-channel images, scaled from the image's stats or a region.
- Linked views: images that share a `ZoomKey` pan and zoom together.
- Watched pixels: a double click keeps a pixel's values in view.
- The inspector: images added from anywhere in your code, in a filmstrip.
- Draw over an image at its zoom and pan (`ImageParams::ImageToScreen()`).
- Touch screens and phones: a finger pans, a pinch zooms (with [Hello ImGui](https://github.com/pthom/hello_imgui)).
- No dependency on OpenCV. A `cv::Mat` is accepted without a copy, when your app opts in.

### C++

ImmVision needs a CMake target named `imgui`. [Hello ImGui](https://github.com/pthom/hello_imgui) provides it, with a backend, and brings the touch gestures. Add Hello ImGui before ImmVision:

```cmake
include(FetchContent)
FetchContent_Declare(hello_imgui GIT_REPOSITORY https://github.com/pthom/hello_imgui.git GIT_TAG v1.93.100)
FetchContent_MakeAvailable(hello_imgui)
FetchContent_Declare(immvision GIT_REPOSITORY https://github.com/pthom/immvision.git GIT_TAG v1.93.100)
FetchContent_MakeAvailable(immvision)

hello_imgui_add_app(my_app main.cpp)
target_link_libraries(my_app PRIVATE immvision)
```

```cpp
#include "hello_imgui/hello_imgui.h"
#include "immvision/immvision.h"

int main()
{
    ImmVision::ImageBuffer image = ImmVision::ImRead("photo.jpg");  // in RGB
    ImmVision::ImageParams params;
    HelloImGui::Run([&] { ImmVision::Image("Photo", image, &params); });
}
```

The main functions:

```cpp
// Display an image, with zoom, pan, pixel values and options. params keeps its state between frames.
void Image(const std::string& label, const ImageBuffer& image, ImageParams* params);
// Display an image, without the options. Returns the mouse position in the image's coordinates.
Point2d ImageDisplay(const std::string& label, const ImageBuffer& image, const Size& imageDisplaySize = Size(), ...);

// The inspector: add images from anywhere in your code, then show them in one window
void Inspector_AddImage(const ImageBuffer& image, const std::string& legend, const std::string& zoomKey = "", ...);
void Inspector_Show();
```

See the [full API](src/immvision/image.h).

#### ImageBuffer

`ImageBuffer` is ImmVision's image: a pointer, a size, a number of channels and a depth.

- **From any buffer** (a view, no copy):

  ```cpp
  // stb_image
  int w, h, ch;
  unsigned char* pixels = stbi_load("photo.jpg", &w, &h, &ch, 0);
  ImmVision::Image("photo", ImmVision::ImageBuffer(pixels, w, h, ch), &params);
  stbi_image_free(pixels);

  // SDL_Surface
  ImmVision::ImageBuffer(surface->pixels, surface->w, surface->h, 4,
                         ImmVision::ImageDepth::uint8, surface->pitch);
  ```

- **From a file**, with the built-in reader (stb_image, in RGB):

  ```cpp
  ImmVision::ImageBuffer image = ImmVision::ImRead("photo.jpg");
  ```

- **An owning allocation:**

  ```cpp
  ImmVision::ImageBuffer image = ImmVision::ImageBuffer::Zeros(640, 480, 3, ImmVision::ImageDepth::uint8);
  ```

- **From OpenCV** (no copy). ImmVision never links OpenCV: your app defines `IMMVISION_HAS_OPENCV` and links it:

  ```cmake
  find_package(OpenCV REQUIRED)
  target_compile_definitions(my_app PRIVATE IMMVISION_HAS_OPENCV)
  target_link_libraries(my_app PRIVATE opencv_core)
  ```

  ```cpp
  cv::Mat mat = cv::imread("photo.jpg");
  ImmVision::UseBgrColorOrder();  // OpenCV reads in BGR. ImmVision's default is RGB.
  ImmVision::Image("photo", mat, &params);
  ```

### Python

The widget comes with [Dear ImGui Bundle](https://github.com/pthom/imgui_bundle) (`pip install imgui-bundle`). It takes NumPy arrays:

```python
from imgui_bundle import immapp, immvision

image = immvision.im_read("photo.jpg")  # a NumPy array, in RGB
params = immvision.ImageParams()

def gui():
    immvision.image("Photo", image, params)

immapp.run(gui)
```

See the [Python API](https://imgui-bundle.pages.dev/api/immvision/) and the [bundle's ImmVision page](https://imgui-bundle.pages.dev/addons/visualization/).

## ImmDebug: a standalone image debugger

ImmDebug shows the images of any running program, during its run or after it ends (post-mortem). Your code sends an image in one line, and the viewer shows it with the widget's tools: zoom, pan, pixel values, colormaps.

![The ImmDebug viewer: the images sent by a program, and the options of a float image](doc/immdebug.jpg)

- **Non-blocking:** a call writes a file and returns at once.
- **Cross-language:** the C++ and Python clients send the same format, to either viewer.
- **One viewer:** launched again, it brings the running one to the front.
- **Post-mortem:** the images stay in `<temp_directory>/ImmDebug/` for 1 hour. Start the viewer after your script ends.

### Python

Install the client and the viewer from PyPI:

```bash
pip install immdebug
```

Start the viewer, in a terminal:

```bash
immdebug-viewer
```

Send images, from your code, a script or a notebook:

```python
import numpy as np
from immdebug import immdebug

image = np.random.randint(0, 255, (480, 640, 3), dtype=np.uint8)
immdebug(image, "random noise")
```

With OpenCV:

```python
import cv2
from immdebug import immdebug, immdebug_bgr

image = cv2.imread("photo.jpg")
immdebug_bgr(image, "original")  # BGR, as OpenCV reads it

gray = cv2.cvtColor(image, cv2.COLOR_BGR2GRAY)
immdebug(gray, "grayscale")
```

See the [immdebug package](immdebug_python/) for its full API.

### C++

Build the viewer:

```bash
git clone https://github.com/pthom/immvision.git
cd immvision && mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . -j
```

The viewer is `bin/immdebug_viewer`. Launch it, so that it receives the images. You may copy it somewhere in your PATH.

Then drop the content of [src/immdebug](src/immdebug) into your project:

```cpp
#include "immdebug/immdebug.h"
#include "immvision/image.h"  // for ImRead

void ProcessImage()
{
    auto image = ImmVision::ImRead("photo.jpg");  // in RGB
    ImmVision::ImmDebug(image, "original");
    // ImmDebugBgr() sends an image in BGR order (OpenCV)
}
```

<details>
<summary>The C++ API</summary>

```cpp
namespace ImmVision
{
    // Send an RGB image to the viewer
    void ImmDebug(
        const ImageBuffer & image,
        const std::string & legend = "",
        const Point2d & zoomCenter = Point2d(),
        double zoomRatio = -1.,
        const std::string& zoomKey = "",
        const std::string& colorAdjustmentsKey = ""
    );

    // Send a BGR image to the viewer (OpenCV users)
    void ImmDebugBgr(
        const ImageBuffer & image,
        const std::string & legend = "",
        const Point2d & zoomCenter = Point2d(),
        double zoomRatio = -1.,
        const std::string& zoomKey = "",
        const std::string& colorAdjustmentsKey = ""
    );
}
```

</details>

## Links

- [CHANGELOG.md](CHANGELOG.md), and the [releases](https://github.com/pthom/immvision/releases)
- [Dear ImGui Bundle](https://github.com/pthom/imgui_bundle), which ships ImmVision for C++ and Python
- License: [MIT](LICENSE)

### Older videos

These tutorials date from the time ImmVision was based on OpenCV. The API has changed since.

- [ImmDebug, the standalone debugger](https://www.youtube.com/watch?v=ztVBk2FN6_8)
- [The ImmVision widget](https://youtu.be/nuJW21-BCkE)

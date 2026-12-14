# Raindrop FX for Plasma

A live KDE Plasma 6 wallpaper that makes your desktop look like a rain-covered window. Droplets merge, slide down the glass, and refract the background. The effect runs locally in Qt Quick and OpenGL.

Choose a local background image and adjust blur, rain density, speed, mist, or droplet lighting. Storm lightning is optional and off by default. The wallpaper starts at 30 FPS with a 1920-pixel render-width cap. Both are configurable.

## Install

The prebuilt package targets **x86-64 Arch Linux with Plasma 6.8.3 and Qt 6.12.1**. For a different Qt setup, build the plugin from source.

Extract the prebuilt package, then run this from the directory containing `com.raindropfx.wallpaper`:

```sh
kpackagetool6 --type Plasma/Wallpaper --install ./com.raindropfx.wallpaper
```

Right-click the desktop, open **Desktop and Wallpaper**, and choose **Raindrop FX** under **Wallpaper Type**. Select a background image and click **Apply**. With Qt Quick backends other than OpenGL, the wallpaper displays the static background.

To remove the plugin, switch to another wallpaper first, then run:

```sh
kpackagetool6 --type Plasma/Wallpaper --remove com.raindropfx.wallpaper
```

## Build from source

Requirements include CMake 3.24+, a C++20 compiler, Qt 6.9+ with Qt Quick, OpenGL and EGL development files, and Node.js 22.13+ with native TypeScript stripping. On Arch Linux, the build dependencies are `base-devel`, `cmake`, `nodejs`, `qt6-base`, `qt6-declarative`, and `libglvnd`.

Run these commands from the repository root:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
kpackagetool6 --type Plasma/Wallpaper --install ./build/com.raindropfx.wallpaper
```

Use `--upgrade` in place of `--install` when updating an installed copy.

## Preview and tests

To preview the wallpaper in a regular window before selecting it in Plasma:

```sh
qml6 build/com.raindropfx.wallpaper/contents/tests/Preview.qml
```

Run the offscreen rendering and QML tests with `ctest --test-dir build --output-on-failure`. The tests use Mesa software OpenGL and require the Plasma and Kirigami QML modules. The renderer and settings were also exercised in a headless Plasma wallpaper component. For the optional seeded simulation comparison, see [upstream provenance](upstream/PROVENANCE.md).

## Credits

The simulation, droplet texture, and shaders come from [SardineFish’s raindrop-fx](https://github.com/SardineFish/raindrop-fx), which was inspired by [Codrops’ RainEffect](https://github.com/codrops/RainEffect). The Plasma port adds a native Qt Quick renderer and wallpaper settings. See the [MIT license](LICENSE) and [upstream notices](upstream/LICENSE).

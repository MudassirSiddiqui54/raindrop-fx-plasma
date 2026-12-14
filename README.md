# Raindrop FX for Plasma

A live KDE Plasma 6 wallpaper that makes your desktop look like a rain-covered window. Droplets merge, slide down the glass, and refract the background. The effect runs locally in Qt Quick and OpenGL.

![Live raindrops refracting the Hanabi wallpaper](docs/preview.jpg)

Choose a local background image and adjust blur, rain density, speed, mist, or droplet lighting. Storm lightning is optional and off by default. The wallpaper starts at 30 FPS with a 1920-pixel render-width cap. Both are configurable.

## Install from the release ZIP

The prebuilt ZIP targets **Arch Linux x86-64 with Plasma 6.8.3 and Qt 6.12.1**. If your setup differs, see [Build from source](#build-from-source).

1. Open [Releases](https://github.com/MudassirSiddiqui54/raindrop-fx-plasma/releases) and download [`raindrop-fx-plasma-v0.1.1-arch-x86_64.zip`](https://github.com/MudassirSiddiqui54/raindrop-fx-plasma/releases/download/v0.1.1/raindrop-fx-plasma-v0.1.1-arch-x86_64.zip) under **Assets**. GitHub’s **Source code (zip)** is for building the plugin yourself.
2. Extract the ZIP. In Dolphin, open the folder that contains the extracted `com.raindropfx.wallpaper` folder, then press **F4** to open a terminal there. Run:

   ```sh
   kpackagetool6 --type Plasma/Wallpaper --install ./com.raindropfx.wallpaper
   ```

   Run it as your regular user. If you already installed the plugin, use `--upgrade` instead of `--install`.

3. Right-click the desktop, open **Desktop and Wallpaper**, and choose **Raindrop FX** in the **Wallpaper Type** dropdown. Choose a background image or keep the default, then click **Apply**.

If you prefer the terminal and saved the ZIP in `~/Downloads`, this performs step 2:

```sh
cd ~/Downloads
unzip -n raindrop-fx-plasma-v0.1.1-arch-x86_64.zip -d raindrop-fx-plasma-v0.1.1
kpackagetool6 --type Plasma/Wallpaper --install \
  ./raindrop-fx-plasma-v0.1.1/com.raindropfx.wallpaper
```

### Remove the wallpaper

Select a different wallpaper in Plasma first, then run:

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

## Inspiration and credits

- [SardineFish’s Raindrop FX source](https://github.com/SardineFish/raindrop-fx) and [WebGL demo](https://sardinefish.github.io/raindrop-fx/). The Plasma port uses its simulation, droplet texture, and shaders.
- [Codrops’ RainEffect source](https://github.com/codrops/RainEffect) and [Rain & Water Effects demo](https://tympanus.net/Development/RainEffect/index.html). This inspired SardineFish’s implementation and the wet-glass effect.
- The preview was captured from the native renderer over [Hanabi](https://github.com/KDE/breeze/tree/Plasma/6.8/wallpapers/Next), by Krystian Zajdel. The background was cropped, blurred, and refracted by the plugin. The preview image is licensed under [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/).

The code is covered by the [MIT license](LICENSE). See the [upstream notice](upstream/LICENSE).

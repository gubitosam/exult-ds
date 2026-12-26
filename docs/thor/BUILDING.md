# Building Exult-Thor

These steps were run on Ubuntu 24.04 (x86-64). The first build takes 5 to 10 minutes on four cores, as it also builds SDL, FluidSynth, mt32emu, Ogg and Vorbis for Android.

## Tools

```
sudo apt install build-essential autoconf automake libtool autoconf-archive pkg-config \
    git unzip cmake ninja-build zlib1g-dev libogg-dev libvorbis-dev libpng-dev openjdk-21-jdk
```

You also need:

- **SDL 3** for the computer you build on, because a few tools of Exult run there. If your system has no package for it, build it from the [release-3.4.22 source](https://github.com/libsdl-org/SDL/tree/release-3.4.22) and add its `lib/pkgconfig` to `PKG_CONFIG_PATH`.
- **Gradle** 8.7 or newer, but not 9 (8.14.9 was used).
- **Android command-line tools, version 12** ([commandlinetools-linux-11076708](https://dl.google.com/android/repository/commandlinetools-linux-11076708_latest.zip)). Put them in `$ANDROID_HOME/cmdline-tools/latest`. The newest version doesn't work: its `sdkmanager` prints package names in another way, and Exult's `configure` then says `34 is not a valid Android SDK version`.

Accept Google's licenses once with `sdkmanager --licenses`. The build then downloads these by itself: platform 34, build-tools 34.0.0, NDK 27.2.12479018 and CMake 3.22.1.

## APK

Build outside of the source tree:

```
export ANDROID_HOME=$HOME/android-sdk
export PATH=$ANDROID_HOME/cmdline-tools/latest/bin:$PATH

cd exult-thor && autoreconf -v -i && cd ..
mkdir build-thor && cd build-thor
../exult-thor/configure --enable-data --enable-android-apk=debug \
    --with-android-arch=arm64-v8a \
    --disable-exult --disable-tools --disable-timidity-midi --disable-alsa \
    --disable-fluidsynth --disable-mt32emu --disable-all-hq-scalers \
    --disable-nxbr --disable-zip-support
make -C files && make -C data && make -C android
```

The result is `android/app/build/outputs/apk/debug/app-debug.apk`. Without `--with-android-arch`, it contains all four kinds of processors and takes four times as long. The Thor needs `arm64-v8a`.

Don't run two builds in the same directory at once, also not a second one while a stopped one still has a Gradle daemon working (`gradle --stop`). They delete each other's files.

If only Exult's own C++ files changed, Gradle may not notice. Delete `android/app/.cxx` and build again.

Install it with `adb install -r app-debug.apk`.

## Test app for the two screens

```
cd android/display-test && gradle assembleDebug
```

It lists the displays, opens a window on each of two, and shows where touches and keys arrive.

## On a computer, with a simulated second screen

```
mkdir build-pc && cd build-pc
../exult-thor/configure && make
```

Set `config/video/dualscreen/enabled` to `yes` in `exult.cfg`, or use **Menu > Game Display > Second screen**. The panel is then a second window of 1240 x 1080 pixels, and the mouse is the finger. Closing that window has the same effect as losing the second display.

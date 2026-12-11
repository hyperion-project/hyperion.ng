# Compiling and Testing Hyperion under LibreELEC (arm64)

This guide describes how to set up a build environment, to build Hyperion using Docker under LibreELEC (`arm64`), and run `hyperiond` directly from the build directory for testing and debugging.

---

## 1. Setup Build Environment

### 1.1 Install the Docker Add-on
Install the **Docker** add-on on your LibreELEC system (via the LibreELEC Add-ons repository).

### 1.2 Download the Hyperion Source Code
Create the target directory and download/extract the Hyperion source code from GitHub:

```bash
mkdir -p ~/hyperion.ng
curl -fsSL https://github.com/hyperion-project/hyperion.ng/archive/refs/heads/master.tar.gz | tar -xz --strip-components=1 -C ~/hyperion.ng
```

> [!NOTE]
> Replace `master` with a specific branch or tag name if you want to build a different revision.
> Alternatively, if `wget` is preferred:
> ```bash
> wget -qO- https://github.com/hyperion-project/hyperion.ng/archive/refs/heads/master.tar.gz | tar -xz --strip-components=1 -C ~/hyperion.ng
> ```

### 1.3 Prepare the Pre-built Dependencies Directory
`./prebuild_deps` must sit inside the Hyperion source directory so Docker can mount and find it, and it must grant write access to `other` (`o+w`):

```bash
cd ~/hyperion.ng
mkdir -p ./prebuild_deps
chmod o+w ./prebuild_deps
```

### 1.4 Download and Extract the Pre-built Package
Download the latest `arm64` `Debug` pre-built dependencies archive (for example, `debian_bookworm-arm64-qt6.4.2-debug-2026-11-21.tar.gz`) from:
https://github.com/hyperion-project/hyperion-deps/releases

Extract it into `~/hyperion.ng/prebuild_deps`:

```bash
tar -xzf debian_bookworm-arm64-qt6.4.2-debug-2026-11-21.tar.gz -C ~/hyperion.ng/prebuild_deps
```

### 1.5 Ensure Compilers Are Executable
Ensure that the FlatBuffers (`flatc`) and Protocol Buffers (`protoc`) compilers have execute permissions:

```bash
chmod a+x prebuild_deps/bin/flatc prebuild_deps/bin/protoc
```

---

## 2. Build Hyperion

### 2.1 First Build (or When CMake Options Change)
`--packages true` is required on the initial build to expose the runtime libraries from Docker that are needed to run Hyperion later:

```bash
cd ~/hyperion.ng
./bin/scripts/docker-compile.sh --verbose --architecture arm64 --type Debug --packages true --local -- -DUSE_PRE_BUILT_DEPS=ON -DPRE_BUILT_DEPS_DIR="./prebuild_deps/"
```

### 2.2 Incremental Build
For subsequent builds where CMake options have not changed, disable packaging and enable `--incremental`:

```bash
cd ~/hyperion.ng
./bin/scripts/docker-compile.sh --verbose --architecture arm64 --type Debug --packages false --local --incremental -- -DUSE_PRE_BUILT_DEPS=ON -DPRE_BUILT_DEPS_DIR="./prebuild_deps/"
```

---

## 3. Prepare Environment for Execution

> [!NOTE]
> Adjust `Hyperion-2.2.2-beta.1-Linux-aarch64` in the paths below if your built version differs.

### 3.1 Create `qt.conf`
Create `./build-bookworm-qt6-arm64/bin/qt.conf` next to `hyperiond` with the following content so Qt can locate its plugins:

```ini
[Paths]
Plugins=../../build-bookworm-qt6-arm64/_CPack_Packages/Linux/TGZ/Hyperion-2.2.2-beta.1-Linux-aarch64/Hyperion/share/hyperion/lib
```

### 3.2 Export Library and Python Paths
Make the packaged shared libraries and Python environment available in your shell session:

```bash
cd ~/hyperion.ng
export LD_LIBRARY_PATH=$PWD/build-bookworm-qt6-arm64/_CPack_Packages/Linux/TGZ/Hyperion-2.2.2-beta.1-Linux-aarch64/Hyperion/share/hyperion/lib:$LD_LIBRARY_PATH
export PYTHONHOME=$PWD/build-bookworm-qt6-arm64/_CPack_Packages/Linux/TGZ/Hyperion-2.2.2-beta.1-Linux-aarch64/Hyperion/share/hyperion
```

---

## 4. Testing

### 4.1 Configure Qt Logging (Optional)
Update `./qtlogging.ini` if you want to trace specific code areas or logging categories.

### 4.2 Start `hyperiond`
Run `hyperiond` in debug mode (`-d`) using a local configuration directory (`-u ./config`):

```bash
cd ~/hyperion.ng
QT_LOGGING_CONF=./qtlogging.ini ./build-bookworm-qt6-arm64/bin/hyperiond -d -u ./config
```

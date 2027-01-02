# Changelog
All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased](https://github.com/hyperion-project/hyperion.ng/compare/2.2.1...HEAD)

### ⚠️ Breaking Changes

---

### ✨ Added

- V4L2/ImageResampler: add support for pixelformats YUV422P and NV21
- New Juggler Effect
- Support for **Robobloq** devices
- Show OS Suspend/Screensaver/-locking support in the About screen
- Color adjustment: Add configurable per-LED brightness hysteresis thresholds to help prevent flicker near black (#1968).
- Serial-LED-Devices: Support to add devices via /dev/serial/by-id (#1511)
- Wayland Screen Grabber and grabber app (xdg-desktop-portal ScreenCast and PipeWire), build option `ENABLE_WAYLAND` (#1096) _Thanks to @aleemont1_
- Gamescope Screen Grabber (PipeWire), build option `ENABLE_GAMESCOPE` (#1096, #2033) _Thanks to @bhill00_
- V4l2-Grabber app: Support to override brightness, contrast, saturation, hue controls via options, plus setting default controls (#2077)
- macOS - Systray: Option to enable/disable autostart at login (#2094) - _Thanks to @sheatsley_
- Black border detector: option to keep LED mapping at original position (#2089)
- Windows DDA Grabber: Support "All Displays" grabbing (#1989)
- Support for the addressable RGB headers of motherboards with a USB lighting controller, device type `usbrgb` (per-LED mode, the controller is detected automatically): **MSI** Mystic Light, **ASUS** Aura USB, **Gigabyte** RGB Fusion 2 USB, also with RGBW strips, and **ASRock** Polychrome USB (#2108) - _Thanks to @dnehring7_
- LED Layout: Classic layout can leave LEDs at the start and end of the strip unmapped, so the frame starts at its physical position - _Thanks to @dnehring7_
---

### 🔧 Changed

 - Windows - Provide more error details if the UI fails to start because the system proxy is enabled (#2005).

- **Fixes:**
  - ImageProcessor - Correct swapped squared multicolor and unicolor mean dispatch in both processing overloads - _Thanks to @Kirorus_
  - Windows DDA Grabber - Prevent image updates when mouse is moved. Provide a Warning on incompatible setting. (#2002)
  - EffectModule - Reference Counting (Use-After-Free) bugs (#2010) - _Thanks to @wr-web_
  - EffectEngine - Follow-up Python C-API null-pointer and stability fixes (#2011)
  - EffectFileHandler - Path traversal vulnerability when saving user-defined effects (#2011)
  - Effects - Effects can be created and deleted without the admin; only scripts of known effects are executed - _Thanks to @Ionavel for reporting and fixing, thanks to @deus-rex-sec to reporting the same _
  - Effects - Effect with uploaded images failed to access the file - _Thanks to @Ionavel for reporting_
  - Effect scripts: Minor stability and style fixes in `pacman.py`, `traces.py`, `trails.py`(#2011)
  - WebUI - Return a valid Content-Type for static assets to prevent module loading failures. Handle OS without Mime-Type database.
  - WebUI - Explain why a password change is blocked, including authorization failures and the need to change the default password before using the API
  - WebUI - An open Remote Control page no longer switches the LED device (or another component) on and off endlessly after its configuration was saved in another browser tab or by another client - _Thanks to @dnehring7_ 
  - WebUI - Scripts can be run in the web interface, e.g. via a token request - _Thanks to @Ionavel for reporting and fixing_
  - WebUI - Scripts can be run in the web interface for instances, LED names
  - MdnsBrowser compile errors when ENABLE_MDNS is false (#2024)
  - LinearColorSmoothing - fix incorrect output interval calculation, fix handling for update frequency >= 1000Hz
  - macOS Screen Capture - Do not take a one-shot screenshot per frame. Use a continuous ScreenCaptureKit stream instead, which is established once. This removes the per-frame shareable content enumeration (WindowServer/replayd CPU) and stops the Screen Recording indicator from flickering, which pinned the macOS Control Center close to 100% CPU (#2046, #2039, #1921)
  - X11/XCB-Grabbers - fix that client leaks when repeatedly enabled/disabled (#2035)
  - ImageToLedsMap - Pixel index was calculated wrong for images with detected borders (#2023)
  - QHttpServer - Fix memory leak
  - OS events - Lock/screensaver events were ignored when Hyperion runs without being a GUI application, although the session bus is available. The WebUI hid the lock options for every non-GUI Hyperion (#2062) - _Thanks to @aleemont1_
  - hyperion-osx - Fix the standalone grabber sending empty images, which the server rejected and which stopped the grabber. Screenshot mode now reports an error instead of saving an empty image (#2075) - _Thanks to @ktgeek_
  - macOS Signal Handler - Exit after a crash instead of hanging at 100% CPU. The stack trace parser assumed the glibc format and faulted on macOS traces - _Thanks to @ashrutarora_
  - V4l2-Grabber - Fix MJPEG support identification and show all supported formats in the help text dynamically (#2072)
  - QT grabber (Windows): saved input "All Displays" is overwritten by "Initialized display 0" during startup (#2065)
  - QT grabber (Windows): Readdress Mouse/LED flickering (#2085)
  - DDA Grabber (Windows): Grabber enters permanent error state when primary display wakes after secondary display (#2031)
  - Logger - Flush each log line written to stdout, so informational messages reach the systemd journal immediately - _Thanks to @dnehring7_
  - Effects - Stopping an effect no longer leaves the LEDs frozen on its last frame, and an effect restarted right after a stop runs - _Thanks to @dnehring7_
  - Hyperion - A FlatBuffer client that disconnects while Hyperion stops no longer crashes the daemon (SIGSEGV in EffectEngine::channelCleared) - _Thanks to @dnehring7_
  - UDP-RAW, DDP and WLED - LEDs with a white channel (RGBW) no longer get wrong colours from memory that was already freed
  - LedDevice - A device that rewrites its LEDs (e.g. Philips Hue with the Entertainment API) no longer ignores all colours when there was no source during the first rewrite interval (#2116)
  - LedDevice - The last LED update is no longer lost, if it arrives while the device is still being written to, before its latch time is over or while the device is being switched off
  - LedDevice - Disabling the device cancels a pending enable retry, so the retry cannot reopen a device that was switched off - _Thanks to @dnehring7_
  - LedDevice - A recoverable error while switching on an enabled device (e.g. a network timeout when a source becomes available again) is retried, instead of leaving the device disabled until it is re-enabled by hand
  - LedDevice - Yeelight: Music Mode selects wrong callback IPv4 with VPN / virtual network adapters (#2129)
  - LinearColorSmoothing - Changing the LED count (LED device or layout) while colours fade no longer reads or writes past the end of the smoothing buffers, which crashed Hyperion
  - LedDevice - A device enabled while there is no source, e.g. by saving its settings, is switched off again, instead of staying on with black LEDs - _Thanks to @dnehring7_
  - LedDevice - Serial devices with a rewrite time keep black rewritten while there is no source. Before, rewriting stopped when a source was cleared, and e.g. WLED on a serial port went back to its default colour
  - RGBW - White algorithms "Cold white" and "Neutral white" no longer dim colours without a white part, e.g. pure red was sent with less than half of its brightness - _Thanks to @Claniel_
  - FlatBuffer: Unauthenticated NV12 image with undersized planes reads past a heap buffer- _Thanks to @JGHyun for reporting_
  - FlatBuffer/Protobuf/API - Image size check overflows - _Thanks to @JGHyun for reporting_
  - FlatBuffer - A message length close to 4 GB overflowed the size check and crashed Hyperion - _Thanks to @Mitchx-Dev for reporting and fixing_
  - ProtoBuf - Unauthenticated message-length overflow crashes Hyperion - _Thanks to @dnehring7 for reporting and fixing_
  - FlatBuffer/Protobuf - A client that resets its connection while a reply is sent no longer crashes Hyperion - _Thanks to @deus-rex-sec for reporting and fixing_
  - SSDPHandler - One SSDP packet with MX 0 ends hyperiond - _Thanks to @Ionavel for reporting and fixing_
  - JSON TCP Socket: Login with the default password from other networks is possible - _Thanks to @Ionavel for reporting_
  - JSON TCP & WebSocket: Connections are not dropped hard any longer for external login attempts with password.
  - Path traversal in the web server when document_root is set - _Thanks to @Ionavel for reporting_
  - JSON-API: Clients without the admin login might subscribe to too much information - _Thanks to @Ionavel for reporting_ 
  - JSON-API: Connection objects are deleted while a command is running - _Thanks to @Ionavel for reporting_ 
  - RGBW - White algorithms "Cold white" and "Neutral white" no longer dim colours without a white part, e.g. pure red was sent with less than half of its brightness

---
### Technical

- EffectEngine: Refactor Python C-extension module to reduce nesting depth and cognitive complexity.
- EffectModule - Refactor and stabilising
- EffectFileHandler: Refactor effect file management
- EffectEngine: Added dedicated `hyperion.effect` debug logging category
- Empty image consistency applied. 0×0 is now the canonical empty image; 1×1 is no longer treated as empty
- ProviderRestAPI - Add error when failing to load Qt SSL
- NetUtils: Improve handling when ENABLE_MDNS is false
- Configure ccache or buildcache only if explicitly requested
- Standalone grabber apps refactored to a shared Options/Cli/Traits template pattern and consolidated under `src/grabberapp/`
- Fixed - docker-compile script, plus support private git package builds
- Update Mbed TLS to v4.2.0, Update protobuf to v36.0,  HID-API to master (v0.16.0), libusb-cmake to v1.0.30-0, rpi_ws281x
- macOS Screen Capture - The capture session scales the display down to the analysis resolution (GPU) instead of converting the full resolution frame on the CPU. In addition, the image is no longer re-sized to the configured capture size for every frame. Reduces Hyperion's CPU usage during screen capture by ~5x (#2046, #2039). Cropping and the 3D modes keep using the full resolution capture.
- macOS bundle - Code signing identity is configurable via `MACOS_CODESIGN_IDENTITY` ('-' = ad-hoc). A stable identity keeps the macOS privacy permissions (e.g. Screen Recording) across rebuilds.
- Housekeeping - GitHub builds
- Script to validate translations files for common malformed placeholder/template tokens that may break the i18n parser
- Script `bin/scripts/usbrgb_info.py` shows what the ASRock, ASUS, Gigabyte and MSI lighting controllers report, to develop the `usbrgb` device and to support new boards
- Update CodeQL runs to exclude external code, plus addressed CodeQL findings
- Debug support - Annotate or crop the image with borders depending on the detected black borders
- Instructions How-To build under LibreElec
- Update mbedTLS to v4.3.0, Update flatbuffers to v26.12.11, Update Protocol Buffers to 37.0, Update hidapi to 0.16.0, Update rpi_ws281x library
- Debian 14 (Forky) armv6 builds supported (#2082)
- Inno Setup 7 is now supported on Windows installer build
- Switched protobuf integration to the Lite runtime to reduce binary size and avoid features that are not required by Hyperion
- GitHub Test package action simplified
- CMake: Cleaner/Less build output - new standalone grabber options (ENABLE_*_EXT)
- CMake: Decoupling (standalone) grabbers from full hyperion target (new hyperion-interface, grabber-base and priority-muxer target)
- Made JsonAPI (and WebJsonRpc) reply asynchronously, removed nested QEventLoops in JsonAPI
- Add async building blocks for network devices (mDNS resolution, REST calls, SSDP discovery)

## [2.2.1](https://github.com/hyperion-project/hyperion.ng/releases/tag/2.2.1) - 2026-04-06

### ✨ Added

- Art-Net - Add RGBW support
- e1.31 - Add new RGBW white algorithm: **Custom white in Kelvins** (`sub_ktemp_white`). Subtracts a white component at a user-defined color temperature (1000–40000 K) from the RGB signal, allowing accurate RGBW conversion for white LEDs with a known color temperature.

---

### 🔧 Changed

- **Fixes:**
  - Art-Net device is limited to 108 DMX channels (36 RGB LEDs) instead of 512 channels (170 RGB LEDs)
  - Image Effect trigger kills Hyperion (#1980)
  - Nanoleaf UI error

---

### Technical

- Fixed - Locally installed flatc/protoc compilers were not found
- ProviderRestAPI - Handle QNetworkAccessManager as direct object
- Update docker compile to reduce prerequisites and allow ninja build

## [2.2.0](https://github.com/hyperion-project/hyperion.ng/releases/tag/2.2.0) - 2026-02-02

### ⚠️ Breaking Changes

- Align Hue Bridge processing to Philips' guidance on security, i.e. no self-signed certificates for orginal bridges

---

### ✨ Added

- Support of RGBW in **e1.31** LED devices.
- Support of RGBW in **WLED, UDP-DDP, UDP-RAW** LED devices.
- HTTPS support for homeassistant LED devices (#1886)
- Hue Bridge - Use https and certificates for all API calls, support Bridge Pro (V3)
- Hue Bridge - Alternate certificate support
- Linux: New DRM/KMS screen grabber with plane-based capture - not feature complete yet
- Home Assistant: Dynamically set brightness for higher dynamic range (#1922)
- Add DRM_FORMAT_RGB565 format to DRM frame grabber
- Add standalone DRM grabber
- Avoid queuing on image processing for output
- Validation of RFC 4122 UUID (Universally Unique Identifier) elements and apply it e1.31 devices config screen

---

### 🔧 Changed

  - Hue Bridge - Wizard updates to support bridge-ids, overall code refactoring
  - USB Grabber - Default hardware control properties are now applied when a new USB grabber is selected (avoids black images)
  - USB Grabber - Correct garbage default control values to avoid save issues (#1928)
  - Windows DDA Grabber - Rewritten grabber internals for better performance & stability and fixed various issues, e.g. screen locking, -orientation handling (#1872), sleep (#1893)
  - Amlogic grabber - Capture image in target size to avoid extra downscaling by CPU
  - Web UI: Update panel title uses "Hyperion - <version>"; skip showing the "nightly" tag in releases list
  - Screen grabbers: Commonized base with getDeviceName/getInputDeviceDetails; explicit constructors; improved error handling
  - Framebuffer grabber: Internal cleanup, consistent device naming, safer mmap usage
  - Logger internals: use smart pointers and clean-ups
  - Align instance source settings for new instances with grabber enable state
  - Forwarder: Clear remote priority 1 when the forwarding instance is stopped

- **Fixes:**
  - UI - Menu is not opened on small (mobile) screens
  - UI - Language is not selectable (#1877)
  - UI - Release were not shown on Update page
  - UI - Fixes for input/format selection
  - UI - Fix that gap-length could get negative
  - UI - Systray Settings is not using the actual port (#1964)
  - UI - Dashboard, wrap long version text
  - UI - Non local network connection is dropped without providing a reason (#1970)
  - CEC-Handler is not stopped  every instance started
  - Qt-Grabber (Windows) does not apply pixel ratio (#1882) - _Thanks to @SolberLight_
  - LED-devices are not retrying to establish connectivity, if supported by the device
  - LED-devices are resolving IP-addresses for API and UDP two times in sequence
  - LED-device updates queue up and let Hyperion crash (#1887)
  - LED-device switch-off were not always executed during instance stopping
  - LED-Device latchTime was not considered correctly
  - LED-Device Adalight LightBerry APA102 Mode not working (#1961)
  - Segfault when turning an LED instance off (#1903)
  - Fix concurrent mDNS resolution (#1906) - _Thanks to @discordianfish_
  - The color of the backlight threshold is green, not white/gray (#1899)
  - Install - Ubuntu 25.10 unable to install due to libcec package (#1934)
  - hyperion-remote/standalone grabbers cannot resolve local address (#1909)
  - RAM Leak with hyperiond. Gbytes in a matter of days. (#1792)
  - Memory Leak with new Hyperion 2.1.1 on Windows 11 (#1892)
  - JSON-API: Instance Command without proper instances is using wrong instance ID
  - Import 2.1.1 config via 2.1.2 UI fails validation (#1907)
  - Memory/Image queuing issue when all instances are stopped but grabber is running
  - Forwarder was not using the correct target instance IDs for JSON requests
  - Flatbuffer/Protobuffer sources are not reconnected after (re)starting a hyperion instance
  - Flatbuffer/Protobuffer breaks, if socket drops while sending a reply
  - Adalight.ino changes due to FastLED update (#1942) _Thanks to @JackSwieper_
  - mdnsBrowser is not stopped properly on shutdown
  - ColorTypes are not correctly initialised to black
  - WebSockets are not closed properly when stopping Hyperion
  - Tracing is not initialized for hyperion remote executables
  - DDA Grabber is entering permanent error state when elevated or policy deny DDA


- **Refactors:**
  - Fixed Image & ImageData and add debug logging (#1792, #1892)
  - Aligned grabbers with reworked Image handling avoiding extra copies
  - Moved Image & LEDData throttling to Callback, limit image size
  - Streamlined LEDDevice code
  - Removed unnecessary allocations. Recreate imageToLedColors only if a parameter changed
  - JSON-API add resillance, e.g. reject instance cmds if no instance is running
  - Logging/Tracing: Introduced qlogging categories to enable dynamic tracing, removed bespoke compile time tracing
  - Handle singletons consistently
  - Adressed Linter findings

---

### 🗑️ Removed

  - Amlogic grabber - Removed support to grab DRM & FB-DEV, i.e.Kodi screens on will not be captued on CoreElec

### Technical

- Update mbedTLS to v3.6.4, Update flatbuffers to v25.9.23, Update rpi_ws281x library
- Have vscode launch configurations working across OS
- Ensure consistent build timestamp
- Windows: added more granular stack tracing

## [2.1.1](https://github.com/hyperion-project/hyperion.ng/compare/2.1.1...HEAD) - 2025-06-14

### 🔧 Changed

- **Fixes:**
  - WebUI unreachable via IPv6 (#1871)
  - Align install_pr script working with default Qt6 builds & show authentication failures (#1871)

- **Build:**
    - Added Debian Trixie to PR-builds for early testing

## [2.1.0](https://github.com/hyperion-project/hyperion.ng/releases/tag/2.1.0) - 2025-06-12

### ⚠️ Breaking Changes

- Rename "-v" & "--verbose" options to "-i" & "--info to not overlap with version information

#### JSON-API
- Standardized subscription update elements: `ledcolors-imagestream-update`, `ledcolors-ledstream-update`, and `logmsg-update` now return data under `data` instead of `result`.
- Global configuration elements are now separated from instance-specific ones.

---

### ✨ Added

- **Windows:** Added a new grabber using **DXGI DDA (Desktop Duplication API)** for improved GPU-based performance. _Thanks to @davidsansome_ (#1745, #1753)
- Support for **bottom-up image** handling using the MF grabber. _Thanks to @Thinner77_ (#1752)
- Support for **FTDI** chip-based LED devices (`WS2812`, `SK6812`, `APA102`). _Thanks to @nurikk_ (#1746)
- Support for **16-bit HD108 LEDs** via SPI. _Thanks to @FutureMan0_ (#1826)
- Support for **HomeAssistant** devices (#1763)
- Support for **Skydimo** devices
- Support for new **Nanoleaf device types**
- Support for **gaps in matrix layout** (#1696)
- Support for **NV12 format** in Flat-Buffer image streams
- Support for **SizeDecimation** in Flat-Buffer inputs
- Support for **temperature adjustment** (#658)
- Configurable **grabber inactivity detection** interval (#1740)
- **Dominant color processing** across the full image, applied to all LEDs (#1853)
- Selectable **source and target instances** in the forwarder
- Import, export, and backup of **Hyperion's configuration** via UI, JSON-API, and CLI (`--importConfig`, `--exportConfig`) (#804)
- Option to **force read-only mode** at startup (`--readonlyMode`)
- **Effects:** Limit update rate to 200 Hz
- **Systray:** Support for multiple instances
- **UI:**
  - Validation to ensure key ports do not overlap across editors/pages
  - Enhanced error dialog with additional details
  - LED preview displays the associated instance name
- **HTTP Server:** Support for **Cross-Origin Resource Sharing (CORS)** (#1496)
- **GitHub builds** Added Windows 11 on arm64 platform

#### JSON-API
- New event subscriptions: `Suspend`, `Resume`, `Idle`, `IdleResume`, `Restart`, `Quit`
- Support for **direct/multi-instance addressing** within single requests (#809)
- `serverinfo` subcommands: `getInfo`, `subscribe`, `unsubscribe`, `getSubscriptions`, `getSubscriptionCommands`
  - [API Overview](https://api.hyperion-project.org/)
- Query/save specific configuration items per instance
- Update frequency limits:
  - Images: 25 Hz
  - Raw LED colors: 40 Hz
  - LED device data: 200 Hz
- Request **instance data** (e.g., image snapshots, LED colors). _Thanks to @xIronic_ (#1839)

---

### 🔧 Changed

- Instances no longer depend on the first instance; any can be created, started, stopped, or removed independently.

- **Security Fixes:**
  - Fixed Cross-Site Scripting (XSS) vulnerabilities (CVE-2024-4174, CVE-2024-4175)
  - Added detailed logs for "Trust on first use" certificates, especially when a certificate can't be stored

- **Fixes:**
  - Broken links in README. _Thanks to @blueicehaller_ (#1780)
  - RGB24/BGR24 cleanup. _Thanks to @Thinner77_ (#1748, #1749)
  - Clarifying comments in MF grabber. _Thanks to @Thinner77_ (#1754)
  - Nanoleaf LED strip overlap error. _Thanks to @geekykayaker_ (#1844)
  - Philips Hue APIv2 support without Entertainment group (#1742)
  - `hyperion-v4l2` screenshot failures (#1722)
  - Token dialog not closing
  - Kodi color calibration and wizard refactor (#1674)
  - Forwarding to custom targets (#1713)
  - Screen capture error (#1824)
  - Python 3.12 crash fixes (#1747)
  - UI LED buffer/layout sync issues
  - Last effect event not cleared in source overview
  - Smoothing issues (#1863)
  - Crash when switching display managers (XCB/X11 to Wayland)
  - Effect not suspended when instance is stopped (#1586)
  - Background effect incorrectly starts when instance is disabled
  - Incorrect target directory built during effect export
  - Removed stale `_logger` object
  - Windows: improper use of “/dev/null”
  - Fragmented HTTP headers causing "incorrect HTTP headers" error (#1688)
  - Misleading "Access Denied" message; disabled "Identify" for the same serial device type (#1737)

- **Web UI:**
  - Workaround that Content type is wrongly resoved (#1692)
  - Sorted instance lists; active instances are now highlighted in dropdowns

- **Networking/UI:**
  - Replaced custom WebSocket implementation with `QWebSockets` (#1816, #1448, #1247, #1130)
  - Fixed mDNS browser deadlock by moving it to a dedicated thread

- **Platform-Specific:**
  - **macOS:** Use `ScreenCaptureKit` on macOS 15+
  - Standalone grabber no longer captures without a connected remote host

- **Layout:**
  - Removed maximum LED limit from matrix layout schema to match UI (#1804)

- **Refactors:**
  - ImageResampler improvements. _Thanks to @Thinner77_ (#1744)
  - Corrected confusing `_noSignalDetected` logic. _Thanks to @Thinner77_ (#1731)
  - Removed unused libraries for Amlogic. _Thanks to @Portisch_ (#1725)
  - GrabberWrapper constructors (#1714)
  - Database access and validation/migration on startup
  - Forwarder cleanup
  - Flatbuffer client/connection handling
  - Decoupled effect definitions from instances
  - Decoupled WebServer from SSDP handler
  - Python effects: support parallel processing (Python 3.12)
  - Corrected threads' affinity
  - Use of smart pointers
  - UI code streamlining
  - Improved `install_pr` script
  - Replaced exceptions by signaling errors in main program and standalone grabbers
  - Enhanced resilience and error handling

  - **Build:**
    - Updated **CompileHowto for macOS**. _Thanks to @Rastafabisch_ (#1757)
    - Added missing `ENABLE_MDNS`. _Thanks to @Links2004_ (#1711)
    - Build system now uses **pre-built dependencies** to reduce resource usage
    - Introduced **CMakePresets** and a **CMakeUserPresets** template
    - GitHub Windows, Pull request artifacts are built with RelWithDebInfo (#1865 )

#### JSON-API
- Consistent token authorization across sessions and single requests
- Improved error messages (e.g., JSON parsing, token issues)
- Random TAN generation per API request (from UI)
- Configuration requests no longer require a running instance
- Commands are ignored during shutdown
- Fixed IPv4-in-IPv6 handling for external connections
- Fixed admin authentication token validation (#1251)
- Fixed error on missing effects in builds
- Corrected mapping type for running instances

---

### 🗑️ Removed

#### JSON-API
- Removed the ability to disable local admin authorization
  - `authorize-adminRequired` is now always `true`
- Removed: `session-updates` subscription
- Deprecated: `serverinfo/subscribe`
  - Use `subscribe` / `unsubscribe` subcommands instead
- Deprecated: DirectX grabber in favour of the new DXGI DDA grabber
- Removed "-c" console option on Windows. Hyperion can be started via terminal to get the required console output

#### Builds
-  Removed builds for following operating system LTS or software component versions, as they are End-of-Life and do not receive maintenance nor security updates any longer
    - Debian Buster
    - Ubuntu Focal Fossa (20.04)
    - Qt5

## [2.0.16](https://github.com/hyperion-project/hyperion.ng/releases/tag/2.0.16) - 2024-01

### Added

- New languages: Hebrew, Indonesian, Ukrainian

**Event Services**
Newly introduced Event Service configuration and consistent handling across all components
- Suspend/Resume & Screen Locking support for MaxOS
- Allow to enable/disable suspend & lock on operating system events (#1633, #1632)
- Scheduled events allowing to suspend,resume, etc. (#1088)
- Configurable CEC event handling

##### LED-Devices

**Philips Hue**

- APIv2 support, incl. full https security and certificate validation
- Multi-Segment device support, e.g. Gradient light
- Use Entertainment area device location for Hyperion layout in addition to manual locations
- Option to layout by focussing on full- or only center of entertainment area
- Wizard supports multiple Hue-Bridge discovery
- Support of DIYHue specifics. DIYHue bridge's name must start with "DIY"
- Backward compatibility for bridges not supporting APIv2 and/or Entertainment API
Note: The wizard will configure an APIv2 capable bridge always with Entertainment to ensure the best experience.

**Nanoleaf**
- Wizard to generate user authorization token allowing users to configure the device via a single window
- Generation of a default layout per device's configuration, including orientation
- Lines support

### Changed

- Updated misleading error messages in case Hyperion is not able to support the suspend/lock feature (#1622)
- Restart Serial Device, if write error occurred
- ws281x - Update logic to identify is user is admin and disable device configuration if not (#1621)
- Hide Hyperion from the Dock on macOS, as all features can be accessed from the menubar - Thanks @Rastafabisch

### Fixed
- Correctly display local language characters in log, e.g. Umlauts
- Fixed that Audio Capture is enabled after reboot automatically (#1581)
- Fixed that Audio Capture is not shown when there is no screen nor video grabber
- Audio Capture settings are no longer ignored (#1630)
- Fixed that the Matrix effect finds its image - Thanks @lsellens
- MDNSBrower - Fixed, if timeout while resolving host occurs
- Non image updates ignored blacklisted LEDs (#1634)
- Fixed that Windows OsEvents failed in non-GUI mode (#1671)
- Addressed serious (#1425) and some smaller memory leaks

##### LED-Devices

**WLED**
- Fixed UI handling, if segment streaming is not supported

**Nanoleaf**
- "Panel numbering sequence" was not configurable any longer
- Number of panels increased during retries (#1643)

### Removed

##### LED-Devices

**Philips Hue**
- "Switch Off On Black" for APIv2, as the original bridge will switch off LEDs itself.
- "Candy Gamma" for APIv2, as the bridge maps the RGB values best per device.

**Nanoleaf**
- Removed "Start Position" in favour of the general Blacklist feature provided

### Technical

- Changed default build from Stretch to Buster
- Support Qt 6.7, Update to Protobuf 25.1, Update mbedTLS to v3.4.0, Update flatbuffers to v23.5.26
- Use C++17 standard as default
- Started using SmartPointers (#981)
- Added Pull Request (PR) installation script, allowing users to test development builds savely on Linux
- Fixed missing include limits in QJsonSchemaChecker - Thanks @Portisch
- Fixed dependencies for deb packages in Debian Bookworm (#1579) - Thanks @hg42, @Psirus
- Fixed git version identification when run in docker and local code
- Address cmake deprecation warnings, cmake 3.5 is required at minimum now
- Address some build warnings
- Removed UniqueConnections from Lambdas, as not supported

## [2.0.15](https://github.com/hyperion-project/hyperion.ng/releases/tag/2.0.15) - 2023-02

### Added

- Audio Grabber to add audio visualization support for both Windows and Linux.
- Support streaming to individual WLED segments (requires WLED 0.13.3+).
To allow segment streaming, enable "Realtime - Use main segment only" in WLED's Sync Interfaces setup screen
- Allow to keep WLED powered on after streaming and restoring state
- Allow to Disable / Enable all instances (#970) by
	- Suspend/Resume support for Linux and Windows (#1493,#1282, #978).
	Suspend/Resume/Restart is supported via API, UI, Systray and hyperion-remote
	- Idle scenario via Screen Locking (Linux/Windows), Screensaver invokation (Linux), hyperion-remote or API
	In Idle, all instances, components will be disabled besides the output processing (LED-Devices, smoothing).
	The current priorities will be cleared and the background effect per instance will be executed, if enabled.
	- Commands toogleSuspend and toggleIdle allow to flip between modes, e.g. might be used to trigger modes by a remote
- Reduced pixel processing to reduce resources on big assignment areas
- Support for squared mean color processing
- Support for dominant color processing on assigned LED areas (#1382). A simple and advanced way is provided. Advanced and high accuracy might be combined with reduced pixel processing to lower CPU usage.
- Add instance# in API response (#1504)

### Changed

- REST API - Increased default timeout to address "Operation cancelled" errors
- LED Devices: Allow to differentiate between recoverable/unrecoverable errors
- Renamed LED area assignment naming to provide clarity on the processing algorithms
- Updated SEDU default baud rates

### Fixed

- Effects/Smoothing:  Effects with dedicated smoothing settings will now run with those settings (even if general smoothing is off)
- No interim color update after streaming and turning off WLED
- LED-Matrix Layout: Add Cabling direction selection element again (#1566)
- Restart correctly, if running as service (#1368)
- Hue-Wizard: In case auto discovery failed, port 80 was not used as default (#1544)
- Send only one reply per Start Instance request (#1551)
- Add instance# in JSON-API replies (aligning to Add instance in websocket response to a subscription #1504 behaviour)
- hyperion-remote: Extracting reply for a configGet request correctly (#1555)
- Grabber fps setting was not applied correctly
- Smoothing:  No empty updates

### Technical
- Add CodeQL for GitHub code scanning
- Update to Protocol Buffers 3.21.12
- Update to Mbed TLS 3.3.0
- Qt6 alignments
- cmake support of libcec without version in lib-name
- Refactor for Python 3.11 deprecated functions

## Removed

## [2.0.14](https://github.com/hyperion-project/hyperion.ng/releases/tag/2.0.14) - 2022-11

Hyperion's November release is not too big, but provides you with the latest updates and fixes. Many thanks to all contributors providing code (xkns, drzony) or translations.

### Added

- New color processing settings: Saturation gain and brightness/value gain. They allow compensating washed out HDR colors on LEDs (#822, #1092, #1142 partially).
- New languages: Catalan & Greek
- USB Capture: Support 3D processing for MJPEG
- Forwarding: Support flat-/proto buffer input
- Adalight: HyperSerial support (High speed protocol by awawa-dev) and support device feedback, show statistics provided by HyperSerial (modified by LordGrey) sketch
- AtmoOrb: Firmware image for Particle/Photon

### Changed

- Serial LED-devices: Ability to select standard Baud rates, as well as defining a custom one
- LED-devices: Do not switch-off device, if background effect is configured and will kick-in soon

### Fixed

- USB-Grabber: Fixed a SEGFAULT when compiled on Ubuntu Server 22.04
- USB Grabber: Fixed memory leak when transforming MJPEG
- ImageResampler: Apply only half crop for 3D to maintain crop ratio
- Remote Control: Update Color calibration values when calibration settings were saved
- Fixed Smoothing got out of sync when saving configuration
- Smoothing: Removed "outputrate" as duplicate to update frequency
- Queue LED-device on/off signals
- UI: Correctly lookup current Instance Name
- Fixed AtmoOrb firmware image

## [2.0.13](https://github.com/hyperion-project/hyperion.ng/releases/tag/2.0.13) - 2022-05-22
### Added

- Allow to build a "light" version of Hyperion, i.e. no grabbers, or services like flat-/proto buffers, boblight, CEC
- Allow to restart Hyperion via Systray
- mDNS support for all platforms inkl. Windows (#740)
- Forwarder: mDNS discovery support and ease of configuration of other Hyperion instances
- Grabber: mDNS discovery for standalone grabbers
- Grabber: Dynamic loading of the Dispmanx Grabber (#1418)
- Flatbuffer/Protobuf are now able to receive RGBA data
- Added the instance number as part of the logline (#910). In the UI Log the instance is presented as a readable name.
- New language: Japanese

##### LED-Devices
- Support retry attempts enabling devices, e.g. to open devices after network or a device itself got available (#1302). Fixes that devices got "stuck", if initial open failed e.g. for WLED, Hue
- New UDP-DDP (Distributed Display Protocol) device to overcome the 490 LEDs limitation of UDP-RAW
- mDNS discovery support and ease of configuration (Cololight, Nanoleaf, Philips-Hue, WLED, Yeelight); removes the need to configure IP-Address, as address is resolved automatically.
- Allow to disable switching LEDs on during startup (#1390)
- Support additional Yeelight models
- Show warning, if get properties failed (Network devices: indication that network device is not reachable)
- LED Layout Classic: Support keystone correction via draggable corner LEDs
- LED Layout Matrix: Support vertical cabling direction (#1420)

### Changed

- Color Smoothing is started in pause mode to save resources, when Hyperion starts with no active source
- Boblight: Support multiple Boblight clients with different priorities
- UI: LED Preview has been given a touch of Ambilight.
- UI: Allow configuration of a Boblight server per LED-instance
- UI: LED Layout - Removed limitations on indention
- UI: Log output and LED preview window can be maximized
- mDNS Publisher: Aligned Hyperion mDNS names to general conventions and simplified naming

##### LED-Devices
- Refactored Philips Hue wizard and LED-Device
- WLED's default streaming protocol is now UDP-DDP. More than 490 LEDs are supported now (requires minimum WLED 0.11.0). UDP-RAW is still supported in parallel (via expert settings).
- Present all serial/TTY devices during discovery in expert mode; no filtering on existing vendor-identifier (Adalight serial USB does not show up in GUI #1458)

### Fixed

- UI: Ensure all configuration and system info response are there before reloading the page (#1430)
- UI: Show all previous log lines in the Log UI (was only working for Debug before)
- UI: Remote control: Treat duration=0 as endless
- UI: Stop Web-Browser capture when user triggers other activities
- Effects: Fix image URL in Matrix effect
- Effects: Fix that start effect is stuck on UI
- Effects: Fixed that effect specific smoothing setup was not applied when effect is started from available- or effects under configuration
- Qt-Grabber: Fixed position handling of multiple monitors (#1320, #1403)
- Standalone grabbers: Improved fps help/error text, fixed default address and port, fixed auto discovery of Hyperion server in hyperion-remote
- hyperion-remote: Show image filename in UI for images sent
- Reworked PriorityMuxer and Subscriptions
- PriorityMuxer: Fix crash when running fore- and background effect in parallel during start-up
- Update Priority, if first LED changes for COLOR update (to reflect color correctly in UI)
- Start JSON and WebServer only,  if Hyperion's instance 0 is available
- Treat http headers case insensitive (RFC 2616)
- Fixed: Signal detection does not switch off all instances (#1281)
- Do not kill application on SIGILL-signal (#1435)
- Fixed Qt version override, e.g. set via QTDIR
- Update jsonschema and checkschema to allow checking hyperion.config.json.default on Windows

##### LED-Devices
- Fixes that the Led-Device output flow was interrupted, by an enabling API request on an already enabled device (#967)
- Yeelight - Workaround: Ignore error when setting music mode = off, but the music-mode is already off (#1372)
- Fixed: Hue Entertainment mode does not resume after no signal (#930)

## Removed
- UI: Removed sessions (of other Hyperions)
- Replaced existing AVAHI/Bonjour code by QMdnsEngine

## [2.0.12](https://github.com/hyperion-project/hyperion.ng/releases/tag/2.0.12) - 2021-11-20
Hyperion's November release brings you some new features, removed IPv6 address related limitations, as well as fixing a couple of issues.

Hyperion packages can be installed now under Ubuntu (x64) and Debian (amd64/armhf) (incl. Raspberry Pi OS) via our own APT server.
Details about the installation can be found in the installation.md and at apt.hyperion-project.org.

### Added

- New LED-device type: Razor Chroma.
Note: Due to Chroma Razer API limitations, only one device can be configured.
- APA102 - Support setting maximum brightness level (1-31)
- New installation method (Drag'n Drop) for macOS.
- hyperion-remote & standalone grabbers: IPv6 support
- New languages: Danish & Hungarian

### Changed

- LED-Devices: Removed IPv6 limitations
- Philips-Hue Wizard optimizations
- JSON/Flatbuffer forwarder: Removed IPv6 limitations
- Allow to import configurations from previous versions

Note: Existing configurations are migrated to new structures automatically

### Fixed

- Fixed API Subscription (e.g. as used by HomeAssistant) (#1351)
- Fixed APA102 protocol aligning to the standard defined, removed Latch-Time as not required by APA102 protocol (#1352, #1132)
- Fixed hyperion-remote when sending multiple Hex-Colors with "Set Color" option
- UI: Fixed "Selected Hyperion instance isn't running" issue (#1357)
- Fixed Database migration version handling
- Fixed Python ModuleNotFoundError (#1109)

### Technical

- Added Qt6 support
- Migrated to MBEDTSL 3

## [2.0.0-alpha.11](https://github.com/hyperion-project/hyperion.ng/releases/tag/2.0.0-alpha.11) - 2021-10-06

The release is primarily fixing issues introduced with alpha 10, but covering other findings too.
Thanks to everybody highlighting real problem areas, as well as to those proactively providing fixes for integration via pull requests.
Besides bug fixing, you will find some smaller enhancements which make everybody’s life easier.

The fact that WS281x devices must run under root caused many headaches before in getting them running.
We did not weaken security, but provide you with an easy to use script to switch the user-id of hyperion going forward. Furthermore, device configuration is blocked, if the environment does not allow it.

### Added:
- Script to change the user Hyperion is executed with.
To run Hyperion with root privileges (e.g. for WS281x) execute <br> `sudo updateHyperionUser -u root`
- Gif effects can source Gifs via URLs in addition to local files as input

- System info screen: Added used config path and "is run under root/admin"
- LED-Device enhancements
  - WS281x: Ensure that a device cannot be configured via the UI when Hyperion is not run with root privileges
  - Nanoleaf: Support discovering additional Nanoleaf devices, e.g. Shapes
  - Nanoleaf: Ability to restore state when Hyperion stops streaming<br>
    Note: In case previous state was a dynamic/temporary effect, the state cannot be restored
  - Nanoleaf: New Feature: allow to overwrite brightness by Hyperion

### Changed:

- The Systemd/Upstart/System-V-Init service registers Hyperion under the name hyperion instead of hyperiond, as this has caused confusion among users in the past.
- WLED and UDP-Raw: Limit maximum LEDs number to 490
- WS281x: Update DMA default as per rpi_ws281x recommendation
- Smoothing is paused when no input source is available (to save resources)
- Disable LED update streaming, if LED updates are not required, Sync. Video-Streaming between Layout and Simulation
- Load configuration of last instance used when loading the UI page, Streamline API requests to avoid unnecessary invocations (#1311)
- BobLight: Priorities are not limited any longer. BobLight can feed Priorities [2-253], default is still 128 (#1269)
- Amlogic grabber: Limit grabber to 30fps during discovery
- Amlogic grabber: Continuous image feed even when paused (to not have LEDs switched off), plus no delay when pausing/unpausing

### Fixed:

- Fixed that Smoothing with "Continuous Updates" disabled does not provides LED updates (#1068, #1240)
- Fixed Issue Blinking / flickering cursor with QT screen capture on Windows (#1328)
- Fixed Colour effect priority is not deleted when Colorpicker is open (double click on delete is required)
- Fixed reuse local SSDP address (#1324)
- Exclude FB Grabber on Amlogic platform, as FB is included in Amlogic Grabber
- Escape XSS payload to avoid execution (#1292)
- Include libqt5sql5-sqlite packaging dependency
- Fixed embedded Python location (#1109)

- LED-Devices
  - Fixed Philips Hue wizard (#1276)
  - Fixed AtmoOrb wizard
  - Fixed that Lightpack device does not core when lack of permissions error (LIBUSB_ERROR_ACCESS)
  - Fixed Atmo/Karate LED count constraint handling
  - Fixed Hue, Disable LED general options (HW Led count & RGB Byte order) as calculated
  - Fixed SPI, Tpm2.Net - Memory issues
  - Fixed: Nanoleaf does not turn on
  - Fixed LED layout - Additional parameters for classic layout were not saved (#1314)
  - Fixed Network LED-Device UI: Trigger getProperties for the configured host, when no hosts were discovered

### Removed:

- Smoothing: Removed "Continuous Updates" flag as it is obsolete.
In case an LED-device requires continuous updates, use the LED-Device's "Rewrite Time" parameter.

## [2.0.0-alpha.10](https://github.com/hyperion-project/hyperion.ng/releases/tag/2.0.0-alpha.10) - 2021-07-17

The focus of this release is on user experience.
We tried as much as possible supporting you in getting valid setup done, as well as providing enough room for expert users to tweak configurations here and there.
The reworked dashboard provides you now with the ability to control individual components, jump to key configuration items, as well as to switch between LED instances easily.
The refined color coding in the user-interfaces, helps you to quickly identify instance specific and global configuration items.

Of course, the release brings new features (e.g. USB Capture on Windows), as well as minor enhancements and a good number of fixes.

Note:

- **IMPORTANT:** Due to the rework of the grabbers, both screen- and video grabbers are disabled after the upgrade to the new version.
Please, re-enable the grabber of choice via the UI, validate the configuration and save the setup. The grabber should the restart.

- Hyperion packages can now be installed under Ubuntu (x64) and Debian (amd64/armhf) (incl. Raspberry Pi OS) via our own APT server.
Details about the installation can be found in the [installation.md](https://github.com/hyperion-project/hyperion.ng/blob/master/Installation.md) and at [apt.hyperion-project.org](apt.hyperion-project.org).
- Find here more details on [supported platforms and configuration sets](https://github.com/hyperion-project/hyperion.ng/blob/master/doc/development/SupportedPlatforms.md)

### Breaking

### Added

- The Dashboard is now a one-stop control element to control instances and link into configuration areas
- LED Instance independent configuration objects (e.g. capturing hardware) are now separated out in the menu
- New menu item "Sources" per LED instances configuration to enable/disable screen or usb grabber per instance

#### Grabbers
- Windows Media Foundation USB grabber (incl. Media Foundation transform/Turbo-JPEG scaling)
- Linux V4L2 Grabber now supports the following formats: NV12, YUV420
- Image flipping ability in ImageResampler/Turbo-JPEG
- UI: Simplified screens for non-expert usage, do only show elements relevant
- Discover available Grabbers (incl. their capabilities for selection), not supported grabbers are not presented. Note: Screen capturing on Wayland is not supported (given the Wayland security architecture)
- USB Grabber: New ability to configure hardware controls (brightness, contrast, saturation, hue), as well as populating defaults
- Configuration item ranges are automatically adopted based on grabber capabilities,
- Grabbers can only be saved with a valid configuration
- Standalone grabbers: Added consistent options/capabilities for standalone grabbers, debug logging support
- Screen grabbers: Allow to set capture frequency, size decimation and cropping across all grabber types
- Screen grabber: QT-Grabber allows to capture individual displays or all displays in a multi-display setup
- Display Signal Detection area in preview (expert users)
- UI: Only show CEC detection, if supported by platform

#### LED-Devices
- Select device from list of available devices (UI Optimization - Select device from list of available devices #1053) - Cololight, Nanoleaf, Serial Devices (e.g. Adalight), SPI-Device, Pi-Blaster
- Get device properties for automatic configuration of number of LEDs and initial layout (WLED, Cololight, Nanoleaf)
- Identify/Test device (WLED, Cololight, Nanoleaf, Adalight)
- For selected devices a default layout configuration is created, if the user chooses "Overwrite" (WLED, Cololight, Nanoleaf, all serial devices, all spi device, pi-blaster)
- Ensure Hardware LED count matches number of lights (Philips Hue, Yeelight, Atmo Orb)
- User is presented a warning/error, if there is a mismatch between configured LED number and available hardware LEDs
- Add udev support for Serial-Devices
- Allow to get properties for Atmo and Karatedevices to limit LED numbers configurable
- Philips Hue: Add basic support for the Play Gradient Lightstrip
- WLED: Support of ["live" property] (https://github.com/Aircoookie/WLED/issues/1308) (#1095)
- WLED: Brightness overwrite control by configuration
- WLED: Allow to disable WLED synchronization when streaming via hyperion
- WLED: Support storing/restoring state (#1101)
- Adalight: Fix LED Num for non analogue output in arduino firmware

- Allow to blacklist LEDs in layout via UI
- Live Video image to LedLayout preview (#1136)

#### Other

- Effects: Support Custom Effect Templates in UI for custom effect creation and configuration
- Effects: Custom effect separation in the systray menu

- New languages - Portuguese (Std/Brazil) & Norwegian (Bokmål)
- New Flags: Russia, Cameroon, Great Britain, England, Scotland

- Provide cross compilation on x86_64 for developers using docker. This includes the ability to use local code, as well as build incrementally

### Changed

- Grabbers use now precise timings for better timing accuracy

- Nanoleaf: Consider Nanoleaf-Shape Controllers
- LED-Devices: Show HW-Ledcount in all setting levels

- System Log Screen: Support to copy loglines, system info and status of the current instance to the clipboard (to share it for investigation)

- Updated dependency rpi_ws281x to latest upstream
- Fix High CPU load (RPI3B+) (#1013)

### Fixed

- Active grabbers are displayed correctly after updating the WebUI
- Issue Crop values are checked against decimated resolution (#1160)
- Framebuffer grabber is deactivated in case of error
- Fix/no signal detection (#1087)

- Fix that global settings were not correctly reflected across instances after updates in other non default instance (#1131,#1186,#1188)
- Fix UI: Handle error scenario properly, when last instance number used does not exist any longer.
- UI Allow to have password handled by Password-Manager (#1263)

- Fixed effect freezing during startup
- Effects were not started from tray (#1199)
- Interrupt effect on timeout (#1013)
- Fixed color and effect handling and duplicate priorities (#993,#1113,#1216)
- Stop background effect, when it gets out of scope (to not use resources unnecessarily)
- Custom Effect Templates (schemas) are now loaded
- Effects: Uploaded images were not found executing custom image effects
- "LED Test" effect description is in wrong order (#1229)

- LED-Devices: Only consider Hardware LED count (#673)
- LED-Devices: Correct total packet count in tpm2net implementation (#1127)
- LED-Hue: Proper black in Entertainment mode if min brightness is set
- LED-Hue: Minor fix of setColor command
- Nanoleaf: Fixed behaviour, if external control mode cannot be set

- System Log Screen: Fixed Auto-Scrolling, Update Look & Feel, Works across multiple Browser tabs/windows, as log stream is not stopped by a new UI

- Rename Instance and Change Password: Modal did not close
- Read-Only mode was not handled in the SysInfo function

- WebSockets: Handling of fragmented frames fixed
- Fixed libcec dependencies

- General language and grammar updates

### Removed

## [2.0.0-alpha.9](https://github.com/hyperion-project/hyperion.ng/releases/tag/2.0.0-alpha.9) - 2020-11-18
### Added
- Grabber: DirectX9 support (#1039)
- New blackbar detection mode "Letterbox", that considers only bars at the top and bottom of picture

- LED-Devices: Cololight support (Cololight Plus & Strip) incl. configuration wizard
- LED-Devices: SK9822 support (#1005,#1017)

- UX: New language support: Russian and Chinese (simplified) (#1005)
- UX: Additional details on Hardware/CPU information (#1045)
- UX: Systray icons added - Issue #925 (#1040)

- Read-Only configuration database support
- Hide Window Systray icon on Hyperion exit & Install DirectX Redistributable
- Read-Only configuration database support

### Changed
- boblight: reduce cpu time spent on memcopy and parsing rgb values (#1016)
- Windows Installer/Uninstaller notification when Hyperion is running (#1033)
- Updated Windows Dependencies
- Documentation: Optimized images (#1058)
- UX: Default LED-layout is now one LED only to avoid errors as in #673
- UX: Change links from http to https (#1067)
- Change links from http to https (#1067)
- Cleanup packages.cmake & extend NSIS plugin directory
- Optimize images (#1058)
- Docs: Refreshed EN JSON API documentation

### Fixed
- Color calibration for Kodi 18 (#1044)
- LED-Devices: Karatelight, allow an 8-LED configuration (#1037)
- LED-Devices: Save Hue light state between sessions (#1014)
- LED-Devices: LED's retain last state after clearing a source (#1008)
- LED-Devices: Lightpack issue #1015 (#1049)
- Fix various JSON API issues (#1036)
- Fix issue #909, Have ratio correction first and then scale (#1047)
- Fix display argument in hyperion-qt (#1027)
- Fix Python reset thread state
- AVAHI included in Webserver (#996)
- Fix add libcec to deb/rpm dependency list
- Fix Hyperion configuration is corrected during start-up, if required
- Fix color comparison / Signal detection (#1087)

### Removed
- Replace Multi-Lightpack by multi-instance Lightpack configuration (#1049)

## [2.0.0-alpha.8](https://github.com/hyperion-project/hyperion.ng/releases/tag/2.0.0-alpha.8) - 2020-09-14
### Added
- Add XCB grabber, a faster and safer alternative for X11 grabbing (#912)
- for Windows: Add binary meta (#932)
- Differentiate between LED-Device Enable/Disable and Switch On/Off (#960) (Fixes: #828)
- AtmoOrb discovery and identification support (#988)
- New AtmoOrb Wizard (#988)
- Added and updated some language files (#900, #926, #916) (DE, CS, NL, FR, IT, PL, RO, ES, SV, TR, VI)
### Changed
- Improved UDP-Device Error handling (#961)
- NSIS/Systray option to launch Hyperion on Windows start (HKCU) (#887)
- Updated some dependencies (#929, #1003, #1004)
- refactor: Modernize Qt connections (#914)
- refactor: Resolve some clang warnings (#915)
- refactor: Several random fixes + Experimental playground (#917)
- Use query interface for void returning X requests (#945)
- Move Python related code to Python module (#946)
- General tidy up (#958)
- AtmoOrb ESP8266 sketch to support device identification, plus small fix (#988)

### Fixed
- webui: Works now with HTTPS port 443 (#923 with #924)
- Adalight issue (#903 with #991)
- Fixed CI: Trigger HyperBian build after release
- Fixed: -DUSE_SYSTEM_MBEDTLS_LIBS=ON - undefined reference (#898)
- set zlib back to system ignore list/revert pr #871 (#904)
- Fixed: logger and led colors (#906)
- Fixed: some more threading errors (#911)
- Fix OSX build (#952)
- AtmoOrb Fix (#988)
- Return TAN to API requests whenever possible (#1002)

## [2.0.0-alpha.7](https://github.com/hyperion-project/hyperion.ng/releases/tag/2.0.0-alpha.7) - 2020-07-23
### Added
- [HyperBian](https://github.com/hyperion-project/HyperBian/releases) - A Raspberry Pi OS Lite image with Hyperion pre installed. (#832)
- An option to reset (delete) the database for the commandline has been added (#820)
- Improve language selection usability (#812)
- re-added V4L2 Input method from old Hyperion (#825)
- Windows: Start Hyperion with a console window `hyperiond -c` (Or new start menu entry) (#860)
- Get process IDs by iterating /proc (#843)
- Dump stack trace on crash (Implement #849) (#870)
- Minor fixes
- New Devices (#875)
  * Yeelight support incl. device discovery and setup-wizard
  * WLED as own device and pre-configuration
- Additional device related capabilities (#875)
  * discover, getProperties, identify, store/restore state and power-on/off available for Philips-Hue, Nanoleaf, Yeelight, partially for Rs232 / USB (Hid)
  * New device capabilities are accessible via JSON-API
  * New REST-API wrapper class in support of network devices, e.g. Philips Hue, Nanoleaf and WLED
  * Flexible SSDP-Discovery incl. RegEx matching and filtering
- Documentation (#875)
  * Process workflow for LED-Devices
  * Documentation of device classes & methods
  * Code template for new LED-Devices available
- CEC detection (#877)

### Changed
- Updated dependency rpi_ws281x to latest upstream (#820)
- Updated websocket-extensions (#826)
- webui: Suppress default password warning (#830)
- webui: Add French, Vietnamese and Turkish (#842)
- Show thread names in GDB for better debugging (#848)
- CompileHowto.md updated (#864)
- Updated Embedded python package (zip) for Linux (#871)
- DBManager: ORDER BY parameter added to getRecord(s) (#770)
- Corrected GitHub Actions badge
- Fix GitHub Actions/Azure Windows Workflow/Pipeline
- Updated submodules flatbuffers/rpi_ws281x (#873)
- LED-Device workflow changed allowing proper suspend/resume & disable/enable scenarios (#875)
- Network LED-Devices will stop sending packages when disabled (#875)
- Rs232 Provider fully reworked and changed to synchronous writes (#875)
- Rs232 configuration via portname and system location (/dev/ style), auto detection is not case-sensitive any longer (#875)
- Additional error handling depending on device type (#875)
- Add Windows compatibility incl. moving to Qt functions (#875)
- Add compatibility for different Qt versions (#875)


### Fixed
- device: Nanoleaf (#829)
- device: LPD8806 Problems fixed (#829)
- Possible crash on shutdown (#846). Issue #668
- Enumerate only V4L2 frame sizes & intervals for framesize type DISCRETE (fix BCM2835 ISP) (#820)
- Fix systemd registration in debian for RPi4 (#820)
- Fix missing define in Profiler & added header notes (#820)
- some Windows Compile issues
- Fix: leaking active effects during quit (#850)
- Correct path for each build configuration
- Fix heap corruption (#862)
- Fix OpenSSL dependencies for Windows (#864)
- Fix resolution change event Fixes part of #620 (#867)
- some code improvements & cleanup (#861) (#872) (#880) (#876)
- some little things, as always (#863)
- AtmoOrb: Buffer length fix and new configuration validations (#875)
- Added missing DMX SubTypes to configuration (#875)
- Fix logger (#885)
  * Make logger thread safe
  * Include timestamp in logs
  * Make logs look a bit more cleaner
- Decrease compile time (#886)
- Fix some data synchronization error (#890)
- Fix Qt screenshot crash (#889)
- Fix crash on startup if no X server available (#892)
- Fix RPC restart of Hyperion (#894)

## [2.0.0-alpha.6](https://github.com/hyperion-project/hyperion.ng/releases/tag/2.0.0-alpha.6) - 2020-05-27
### Breaking
The release package names have been adjusted.\
If you used a `.deb` package please uninstall it before you upgrade
- Check for the package name `apt-cache search hyperion`. You may see now a entry like `hyperion-x86`, `hyperion-rpi`
- Remove with the correct name `sudo apt-get remove hyperion-XX`
- Now install the new .deb as usual. From now on the package is just called `hyperion`

### Added
- [Documentation](https://docs.hyperion-project.org) for Hyperion (#780)
- Hyperion can be compiled on windows. [Issues list](https://github.com/hyperion-project/hyperion.ng/issues/737) (#738)
- effect: New plasma/lava lamp effect (#792)
- device: Philips Hue Entertainment API now available as new device. [Read about requirements](https://docs.hyperion-project.org/en/user/LedDevices.html#philipshue) (#806)
- webui: Philips Hue Entertainment API Wizard (#806)
- webui: Toggle-Buttons for Component Remote Control (#677) (#778)
- webui: Add Trapezoid to LED Layout creation (#791)

### Changed
- webui: Dark mode adjustments (#789)

### Fixed
- device: Rewrite-/LatchTime definitions for all devices adjusted (#785) (#799)
- device: Nanoleaf crashes hyperion
- Documentation for Hyperion (#780)
- webui: Hide v4l2 if not available (#782)
- Documentation fixes (#790)

### Removed
- Linux 32bit packages are no longer available for download. Also the `.sh` packages are gone.
- Mac `.dmg` package disabled because of new apple restrictions. Please use the `tar.gz` instead.

## [2.0.0-alpha.5](https://github.com/hyperion-project/hyperion.ng/releases/tag/2.0.0-alpha.5) - 2020-04-17
### Added:
- WebUI Dark Mode (#752) (#765)

### Fixed:
- SSDP Discovery reliability (#756)
- Some effects are running extreme slowly (#763)
- JsonAPI error "Dead lock detected" (2e578c1)
- USB Capture only in Black and white (#766)

### Changed:
- Check if requested Instance is running (#759)
- V4L2 enhancements (#766)
- Stages are now used in Azure CI/CD (9ca197e)

## [2.0.0-alpha.4](https://github.com/hyperion-project/hyperion.ng/releases/tag/2.0.0-alpha.4) - 2020-03-27
### Fixed:
- Memoryleaks & Coredump, if no Grabber compiled (#724)
- Resolve enable state for v4l and screen capture (#728)
- Enable/Disable loops for components
- Runs now on x86_64 LibreElec (missing libs) (#736)
- Brightness compensation is now visible for configuration (#746)
- Prevent malformed image size for effects with specific led layouts (#746)

### Changed:
- SIGUSR1/SIGUSR2 implemented again (#725)
- V4L2 width/height/fps options available (#734)
- Swedish translation update

## [2.0.0-alpha.3](https://github.com/hyperion-project/hyperion.ng/releases/tag/2.0.0-alpha.3) - 2020-03-01
### Added
- Package Update Descriptions on WebUi (#694)
- Pull Requests will now create artifacts for faster testing!

### Fixed
- Led Matrix Layout - Save/Restore (#669) (#697)
- New hue user generation (#696)
- Nanoleaf - Udp Network init was missing (#698)
- Multiple memory leaks and segfault issues in Flatbuffer Forwarder

## [2.0.0-alpha.2](https://github.com/hyperion-project/hyperion.ng/releases/tag/2.0.0-alpha.2) - 2020-02-20
### Added
- Swedish Translation (#675)
- Dutch translation from [Kees](mailto:kees@vannieuwenhuijzen.com), [Nick](mailto:nick@doingcode.nl) & [Ward Wygaerts](mailto:wardwygaerts@gmail.com)
- Polish translation from [Patryk Niedźwiedziński](mailto:pniedzwiedzinski19@gmail.com)
- Romanian translation from [Ghenciu Ciprian](mailto:g.ciprian@osn.ro)

### Changed
- Smoothing comp state on startup (#685)
- Azure GitHub release title (#686)
- SSL/Avahi problems in previous release (#689)
- WebUI Version Check to SemVer. Also adds "Alpha" Channel (#692)

### Removed
- Travis CI tests (#684)

## [2.0.0-alpha.1](https://github.com/hyperion-project/hyperion.ng/releases/tag/2.0.0-alpha.1) - 2020-02-16
### Added
- Initial Release

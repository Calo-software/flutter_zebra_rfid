# flutter_zebra_rfid

Connect Zebra RFID readers and barcode scanners to Flutter apps on Android and iOS. Use the [Capture Device API](#15-capture-device-orchestration) to manage a reader and scanner together, or use the [RFID API](#5-basic-usage) for reader-only workflows.

> **Upgrading an existing app?** The bundled iOS SDKs now require **iOS 17 or later**. Android still requires **API 30 or later**. Follow the [migration guide](#17-migration-guide) before rebuilding.

> **Note:** Large portions of this repository (code, Gradle wiring, and documentation) were generated or refactored with help from large language models and then reviewed in this project.

## Contents

1. [Features](#1-features)
2. [Getting Started](#2-getting-started)
3. [Android Setup Notes](#3-android-setup-notes)
4. [iOS Setup Notes](#4-ios-setup-notes)
5. [Basic Usage](#5-basic-usage)
6. [Error Codes](#6-error-codes)
7. [Diagnostics Snapshot](#7-diagnostics-snapshot)
8. [Auto-Reconnect Behavior](#8-auto-reconnect-behavior)
9. [Inventory Watchdog](#9-inventory-watchdog)
10. [RF Parameters](#10-rf-parameters)
11. [Scanning Suppression (Home Screen Quiet Mode)](#11-scanning-suppression-home-screen-quiet-mode)
12. [Tag Locating](#12-tag-locating)
13. [Bluetooth Pairing (Android)](#13-bluetooth-pairing-android)
14. [Reader Region Configuration (Android)](#14-reader-region-configuration-android)
15. [Capture Device Orchestration](#15-capture-device-orchestration)
16. [Barcode Scanner Topology](#16-barcode-scanner-topology)
17. [Migration Guide](#17-migration-guide)
18. [User Handoff & Hardware Verification](#18-user-handoff--hardware-verification)
19. [Roadmap & Contributing](#19-roadmap--contributing)

## 1. Features
- Indexed reader discovery + guarded connection state machine
- Connection timeout (10s) with single internal retry
- Structured `ReaderErrorCode` taxonomy
- Diagnostics snapshot (attempt counts, last error, durations, locating)
- Auto‑reconnect (bounded exponential backoff) on unexpected disconnect
- Safe inventory start/stop with trigger debounce & watchdog (max duration + inactivity)
- Multi-tag locate support with relative distance measurements
- RF parameter introspection (receiveSensitivityIndex, rfModeTableIndex placeholder)
- Bluetooth discovery and pairing helpers for Zebra readers on Android
- Reader regulatory region discovery and apply APIs on Android
- Hardware-aware barcode scanner endpoints for built-in terminal scanners, RFD sled scanners, and external Zebra scanners
- Capture Device orchestration for phone + Bluetooth combo reader and TC22 + RFID sled topologies
- Combined example-app Scan Log that color-codes RFID versus barcode scans

## 2. Getting Started
Use Flutter 3.44 or later with Dart 3.12 or later. The plugin bundles all three native SDKs.

To try this checkout before release, add a local dependency to your app's `pubspec.yaml`. Adjust the path to point to the plugin root.

```yaml
dependencies:
  flutter_zebra_rfid:
    path: ../flutter_zebra_rfid
```
Run `flutter pub get` and import the plugin in your Dart code.

```dart
import 'package:flutter/foundation.dart' show debugPrint;
import 'package:flutter_zebra_rfid/flutter_zebra_rfid.dart';
```

### Bundled Zebra SDKs

| Platform | Bundled version | Zebra source |
| --- | --- | --- |
| Android RFID and scanner control | API3 `2.0.5.297` | [Android RFID SDK](https://www.zebra.com/us/en/support-downloads/software/rfid-software/rfid-sdk-for-android.html) |
| iOS RFID | `1.2.46` | [123RFID iOS package 1.2.47](https://www.zebra.com/us/en/support-downloads/software/rfid-software/zebra-rfid-sdk-for-ios.html) |
| iOS barcode scanner | `1.4.48` | [Zebra Scanner SDK](https://github.com/ZebraDevs/Zebra-Scanner-SDK-iOS-SPM/releases/tag/1.4.48) |

The iOS package contains RFID SDK 1.2.46 and an older Scanner framework. This plugin uses the standalone ZebraScannerSDK instead. Avoid linking a second copy of the scanner SDK in the host app.

## 3. Android Setup Notes

### Important: TC22/TC27 Built-in RFID Configuration
**If you're using a TC22 or TC27 with built-in RFID:** The internal RFID reader may be disabled in device settings, or your TC22 model may not include RFID hardware (not all TC22s have built-in RFID). The Zebra SDK accesses RFID directly via the RFID API - **DataWedge is for barcode scanning only, not RFID.**

📱 **See [TC22_QUICKSTART.md](TC22_QUICKSTART.md) for configuration steps**

Or read the detailed troubleshooting guide: [USB_TROUBLESHOOTING.md](USB_TROUBLESHOOTING.md)

**Quick check:**
1. Settings → Device Settings → RFID (enable if available)
2. Verify your TC22 model includes RFID (check device label)
3. Test with Zebra's "123RFID Mobile" app
4. Reboot device

Without RFID enabled in device settings, you'll only see external Bluetooth readers (like RFD40), not the built-in USB reader.

---

### Android build configuration

- Set `minSdk` to at least 30. The [example app](example/android/app/build.gradle) uses `compileSdk` 36 and Java 17.
- The plugin declares USB host support and Bluetooth permissions in its [manifest](android/src/main/AndroidManifest.xml). USB discovery can run without Bluetooth discovery permissions.
- If manifest merging reports an `android:label` conflict, keep your app label and add `tools:replace="android:label"` to the existing `<application>` element. See the [example manifest](example/android/app/src/main/AndroidManifest.xml) for the `tools` namespace.

Gradle resolves `rfidapi3lib-2.0.5.297.aar` from the plugin's local Maven repository. The AAR contains RFID and scanner control. Remove any duplicate Zebra AARs from your app's `android/app/libs` directory. Gradle recreates missing local Maven artifacts from `android/RFIDAPI3Library` when configuring the build.

## 4. iOS Setup Notes

1. Use Xcode 16 or later. Set the Runner deployment target to **17.0** or higher for Debug, Profile and Release. Set the same version in the [Podfile](example/ios/Podfile) with `platform :ios, '17.0'`.
2. Add `NSBluetoothAlwaysUsageDescription` and the `UISupportedExternalAccessoryProtocols` entries for your hardware to [Info.plist](example/ios/Runner/Info.plist). Explain why your app needs Bluetooth.
3. If your app communicates with accessories in the background, enable the relevant Background Modes in Xcode for external accessories and Bluetooth LE.
4. Run `flutter pub get` from the app root, then `pod install` from its `ios` directory. Open `Runner.xcworkspace` in Xcode.

The plugin supports external readers and scanners on iOS. Bluetooth pairing helpers and reader region configuration return `unsupported`. Pair devices in iOS Settings when required.

## 5. Basic Usage
For a single reader, subscribe to discovery updates before refreshing. Present the returned readers in your UI and pass the selected reader to `connect`. Keep the subscriptions for the lifetime of the screen and cancel them when it closes.

```dart
final api = FlutterZebraRfidApi();

final readers = api.onAvailableReadersChanged.listen((available) {
  // Update the device picker. An empty list means no readers were found.
});
final tags = api.onTagsRead.listen((batch) {
  // Update the inventory view with the tags from this batch.
});
final errors = api.onReaderConnectionError.listen((error) {
  // Show a recovery action based on error.code.
});

Future<void> refresh() =>
    api.updateAvailableReaders(connectionType: ReaderConnectionType.all);

Future<void> connect(Reader selected) =>
    api.connectReader(readerId: selected.id);

Future<void> stopListening() async {
  await readers.cancel();
  await tags.cancel();
  await errors.cancel();
}
```

Call `refresh()` when opening the picker. Watch `api.onReaderConnectionStatusChanged` for the connected state before scanning. Press and release the reader trigger to start and stop inventory. Listen on `api.onBatteryDataReceived` for battery updates and call `await api.triggerDeviceStatus()` to request a fresh reading.

Supported PP+ sleds report Zebra battery statistics, including health and cycle
count when available; other readers use Zebra's standard battery event.
`BatteryData.level` remains for compatibility, while new code should use
`BatteryData.percentage` and inspect `source`/`sourceLabel` when displaying the
value.

## 6. Error Codes
| Code | Meaning | Typical Action |
|------|---------|----------------|
| timeout | Connect exceeded allowed duration | Offer retry / surface network or BT hint |
| alreadyConnecting | A connect attempt is in-flight | Disable UI button until resolved |
| notConnected | Operation needs active reader | Prompt user to connect first |
| invalidReaderIndex | Provided index out of range | Refresh device list and reselect |
| noAvailableReaders | Discovery returned none | Prompt user to pair/enable device |
| sdkOperationFailure | Underlying Zebra SDK threw error | Log & allow retry |
| sdkInvalidUsage | Mis-ordered API usage (e.g., start before connect) | Correct call order |

## 7. Diagnostics Snapshot
Call `diagnostics()` for a lightweight point‑in‑time struct. Recommended usage:
- Show on a hidden developer panel
- Attach to bug reports
- Poll only on demand (avoid high-frequency loops)

Fields (current set): `connectionState`, `connectAttempts`, `lastErrorCode`, `lastErrorMessage`, `lastConnectStartMs`, `lastConnectDurationMs`, `isLocating`, `scanningEnabled`, `scanningEnabledLastToggleMs`.

## 8. Auto-Reconnect Behavior
Triggered only on unexpected disconnect (not manual user disconnect). Backoff schedule:
`1s → 2s → 4s → 8s → 15s` (max 5 attempts). If exhausted, an error is emitted and state returns to DISCONNECTED.

Client Guidance:
- Do NOT implement a parallel reconnect loop—let the plugin finish attempts first.
- If you need custom policy, open an issue; configuration hooks are planned.

## 9. Inventory Watchdog
Prevents runaway scanning when trigger release events are missed.
- Max session length: 30 seconds
- Inactivity cutoff: 5 seconds (no tags read)
When tripped, inventory automatically stops; you may restart if desired.

## 10. RF Parameters
- `receiveSensitivityIndex`: Read‑only snapshot of current device receive sensitivity (nullable if unsupported)
- `rfModeTableIndex`: Present but currently null on Android until underlying accessor validated

Use these for diagnostics rather than user‑facing configuration (configuration APIs may be added later).

## 11. Scanning Suppression (Home Screen Quiet Mode)
Sometimes you want hardware trigger pulls to be ignored (e.g., while the user is on a non‑inventory screen). Use the suppression API:

```dart
final api = FlutterZebraRfidApi();
await api.setScanningEnabled(enabled: false); // disables trigger-started inventory; stops current inventory
// ... navigate to home screen ...
await api.setScanningEnabled(enabled: true); // re-enable when entering scanning workflow
```

Behavior:
- When disabled, trigger press/release events are ignored.
- If an inventory session is active when disabled, it is stopped immediately (with tag purge scheduled as normal).
- Diagnostics exposes `scanningEnabled` and the last toggle timestamp so you can confirm state remotely.

UI Hint: Show a small badge or icon when scanning is globally disabled to avoid confusion.

## 12. Tag Locating
The plugin supports Zebra's multi-tag locate feature, which provides relative distance measurements to help you find specific RFID tags. This is useful for scenarios like locating a specific item in a warehouse or retail environment.

### How it Works
Tag locating uses the RSSI (Received Signal Strength Indicator) and Zebra's MultiTagLocate API to calculate relative distances to specified tags. When locating is active:
- The reader continuously scans for the specified tags
- Android scales the SDK's relative distance reading to a value between 0.0 and 1.0
- Tags are reported via the `onTagsLocated` stream with `relativeDistance` values

### Usage Example
```dart
final api = FlutterZebraRfidApi();

// Listen for locate events
api.onTagsLocated.listen((tags) {
  for (final tag in tags) {
    debugPrint('RSSI: ${tag.rssi}');
    if (tag.relativeDistance != null) {
      final percentage = (tag.relativeDistance! * 100).toStringAsFixed(0);
      debugPrint('Relative distance: $percentage%');
    }
  }
});

// Replace these sample IDs with EPCs from your inventory.
final tagsToLocate = [
  RfidTag(id: 'E28011700000000000000001', rssi: 0), // RSSI value is ignored for locate input
  RfidTag(id: 'E28011700000000000000002', rssi: 0),
];

await api.startLocating(tags: tagsToLocate);

// ... user moves around to find tags ...

// Stop locating when done
await api.stopLocating();
```

### Important Notes
- **Calibration RSSI**: The implementation currently uses a default calibration RSSI of -50 dBm. This value may need adjustment based on your tag types and environment for optimal accuracy.
- **Active during locate**: While locating, the reader continuously scans for the specified tags. Regular tag reads via `onTagsRead` may still occur depending on reader configuration.
- **Diagnostics**: The `isLocating` field in the diagnostics snapshot indicates whether a locate session is currently active.
- **Platform Support**: Currently implemented for Android. iOS support is pending.

### UI Recommendations
- Display distance as a visual indicator (progress bar, proximity meter, color gradient)
- Provide audio or haptic feedback as the user gets closer to the target tag
- Show RSSI values alongside distance for advanced users/debugging
- Allow users to easily switch between normal inventory and locate modes

## 13. Bluetooth Pairing (Android)
The plugin now exposes Android-side Bluetooth discovery and pairing helpers for Zebra readers.

Available APIs:
- `startBluetoothScan()` starts classic discovery and BLE scanning together.
- `stopBluetoothScan()` stops any active scan.
- `getBondedDevices()` returns already-paired devices.
- `pairBluetoothDevice(address: ...)` initiates pairing for a specific device.

Available streams:
- `onBluetoothDeviceDiscovered`
- `onBluetoothScanStatusChanged`
- `onBluetoothPairingResult`

Example:
```dart
final api = FlutterZebraRfidApi();

api.onBluetoothDeviceDiscovered.listen((device) {
  debugPrint('Discovered a scanner. Paired: ${device.isPaired}');
});

api.onBluetoothPairingResult.listen((result) {
  debugPrint('Pairing ${result.success ? 'succeeded' : 'failed'}');
});

await api.startBluetoothScan();
// Call this from the picker when the user selects a discovered device.
Future<void> pair(BluetoothDevice device) async {
  await api.stopBluetoothScan();
  if (!device.isPaired) {
    await api.pairBluetoothDevice(address: device.address);
  }
}
```

Notes:
- Android requests Bluetooth permissions only when Bluetooth discovery or pairing is actually used.
- USB reader discovery does not depend on these BLE prompts.
- On iOS, these helper APIs currently return `unsupported`.

## 14. Reader Region Configuration (Android)
Some Zebra readers refuse RFID operations until a regulatory region is configured. The plugin now exposes helpers to inspect and apply supported regions on Android.

Available APIs:
- `supportedReaderRegions()` returns the supported region list for the current or last-selected reader.
- `setReaderRegion(regionCode: ...)` applies a selected region.

The Android implementation also attempts a limited recovery path when the Zebra SDK reports `RFID_READER_REGION_NOT_CONFIGURED`, which helps surface supported regions instead of failing silently.

Example:
```dart
final api = FlutterZebraRfidApi();

final regions = await api.supportedReaderRegions();
// Let the user select the correct region for the deployment location.
Future<void> applyRegion(ReaderRegion selected) async {
  if (regions.any((region) => region.code == selected.code)) {
    await api.setReaderRegion(regionCode: selected.code);
  }
}
```

Notes:
- Region configuration is Android-only in this release.
- The example app includes a `Set Region` action for this workflow.
- iOS currently returns `unsupported` for these calls.

## 15. Capture Device Orchestration
Use the Capture Device API when your app should select one physical working setup and let the plugin manage the RFID and barcode capability paths behind it.

```dart
final capture = FlutterZebraDataCaptureApi();

capture.capture.onAvailableCaptureDevicesChanged.listen((devices) {
  // Show Capture Devices as the primary user-facing choices.
});

capture.capture.onActiveCaptureDeviceChanged.listen((device) {
  debugPrint('Capture status: ${device?.status}');
});

await capture.capture.refreshCaptureDevices();
final devices = await capture.capture.onAvailableCaptureDevicesChanged.first;
if (devices.isNotEmpty) {
  await capture.capture.connectCaptureDevice(
    captureDeviceId: devices.first.id,
  );
}
```

The first supported topologies are:
- Phone plus Bluetooth combo reader, where the external Zebra unit provides RFID and barcode capabilities.
- TC22 docked into an RFID sled, where the sled provides RFID and the TC22 built-in imager provides barcode through DataWedge.

Capture Device status can be `connected`, `degraded`, or `error`; per-capability status and errors identify whether RFID, barcode, or both need attention. If automatic barcode matching is uncertain, call `setCaptureDeviceBarcodeOverride(...)` with a discovered barcode endpoint.

The example app opens on a Capture tab for this workflow, while the RFID and Barcode tabs remain available for lower-level troubleshooting.

## 16. Barcode Scanner Topology
The plugin exposes barcode scanners as topology-aware endpoints so apps can handle mixed hardware, such as a TC22/TC27 built-in imager plus an RFD40/RFD90 sled barcode scanner.

```dart
final capture = FlutterZebraDataCaptureApi();

capture.barcode.onAvailableBarcodeScannersChanged.listen((endpoints) {
  // Show a picker when more than one endpoint is present.
});

capture.barcode.onBarcodeRead.listen((barcode) {
  debugPrint('Barcode received from ${barcode.source}');
});

await capture.barcode.refreshBarcodeScanners();
final endpoints = await capture.barcode.onAvailableBarcodeScannersChanged.first;
if (endpoints.length == 1) {
  await capture.barcode.setActiveBarcodeScanner(
    endpointId: endpoints.first.endpointId,
  );
}
```

Android uses two barcode paths:
- DataWedge for built-in Zebra terminal scanners. DataWedge is barcode-only and does not configure RFID.
- Zebra Scanner Control SDK for external Bluetooth/USB scanners and sled scanners where exposed by the SDK.

When multiple barcode endpoints are available, the plugin reports all of them and leaves active scanner selection explicit. Barcode events include endpoint/source metadata where available, making it visible whether a scan came from the terminal scanner or an attached sled.

The example app includes a barcode tab that lists endpoints by hardware source, allows selecting the active scanner, and shows recent scans with source metadata.

## 17. Migration Guide
### Upgrading the bundled SDKs

| Platform | Previous SDK | New SDK | App change |
| --- | --- | --- | --- |
| Android API3 | 2.0.5.275 | 2.0.5.297 | Keep `minSdk` at 30 or higher. |
| iOS RFID | 1.1.94 | 1.2.46 | Raise the app and Podfile deployment targets to 17.0 or higher. |
| iOS Scanner | 1.4.43 | 1.4.48 | Remove any manually linked `ZebraScannerFramework`. CocoaPods supplies `ZebraScannerSDK` through the plugin. |

If your app must support iOS 16 or earlier, keep the previous plugin revision. When upgrading, follow the [iOS setup steps](#4-ios-setup-notes) and rebuild the native app on each platform. Hot reload cannot replace the bundled libraries.

After installing the new build, connect a reader, scan a tag, scan a barcode, and reconnect after disconnecting. On a TC22 with a sled, verify that barcode events come from the selected scanner and RFID events come from the sled.

### Migrating older connection flows

The low-level RFID and barcode APIs remain available. For apps that connect them separately, review the [Capture Device workflow](#15-capture-device-orchestration) and the [earlier migration notes](docs/MIGRATION_vNEXT.md).

## 18. User Handoff & Hardware Verification
Use [Plugin User Handoff](docs/PLUGIN_USER_HANDOFF.md) when passing this release to app teams or plugin consumers.

Use [Capture Device Manual Test Matrix](docs/CAPTURE_DEVICE_MANUAL_TEST_MATRIX.md) for hardware verification across:
- Android phone plus Bluetooth combo reader
- iOS phone plus Bluetooth combo reader
- TC22 docked into RFID sled with TC22 built-in barcode scanner

The example app has four tabs:
- **Capture**: primary setup connection workflow.
- **RFID**: lower-level RFID troubleshooting.
- **Barcode**: lower-level barcode endpoint troubleshooting.
- **Scan Log**: combined RFID and barcode scan evidence, color-coded by type.

## 19. Roadmap & Contributing
Roadmap: [Roadmap](docs/ROADMAP.md)

Contributions welcome once core parity stabilizes. Please include:
1. Clear description & rationale
2. Test scenario or reproducible steps
3. Diagnostics snapshot (if a runtime issue)

## License
See the [license](LICENSE).

## Disclaimer
This project is not affiliated with Zebra Technologies. All SDK binaries remain subject to original vendor licensing.

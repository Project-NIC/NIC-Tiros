<div align="center">

# Compatibility

**What runs on which system, from which version, and why not elsewhere.**

↑ [NIC-Tiros](README.md)

</div>

---

Every line rests on its maker's own page, the sources numbered at the end; where only a third
party's page was found, it says so. **Nothing here has run on a board yet:** there is none. Ham's
pages have run in Chromium against a Ham made up in the browser, and the rest is by the documents
alone, each to be tried with the first boards. A dash: not made for it.

## What the user meets

| what | Windows | macOS | Linux | Android | iPhone, iPad | what it needs |
|---|---|---|---|---|---|---|
| **Ham's page** (`ham/page/index.html`), from Ham or opened as a file | Chrome 69, Edge 79, Firefox 62, Opera 56 | the same, and Safari 13 | Chrome 69, Firefox 62, Opera 56 | Chrome 69, Firefox 79, Samsung Internet 10.0 | Safari 13 (iOS 13), and the browsers there on its engine [2] | WebAssembly, pointer events, `Array.flat` [1]; its rows spaced from Chrome 84, Firefox 63, Safari 14.1 (iOS 14.5), cramped before |
| **a unit's firmware through Ham's page**, by radio | as Ham's page | as Ham's page | as Ham's page | as Ham's page | as Ham's page | Ham on the network; an image signed for MCUboot |
| **Ham's Wi-Fi given over Bluetooth LE** (`ham/page/setup.html`) | Chrome 85, Edge 85, Opera 71 | Chrome 85, Edge 85, Opera 71; not Safari | off unless switched on in the browser [1] | Chrome 85, Samsung Internet 14.0; not Firefox | none: Safari has no Web Bluetooth [1]; Bluefy has it, iOS 12 on [3], untried | Web Bluetooth with `writeValueWithResponse` [1], on a secure page: HTTPS or a file [4] |
| **Ham on the USB cable**, a network adapter (CDC-NCM), its page at 192.168.7.1 | Windows 11 (`UsbNcm.sys`); Microsoft lists it for 11, not 10 [5] | a driver of its own, by makers of such adapters [6]; no Apple page found | the kernel's `cdc_ncm` [7] | 13 on, the interface named `eth`; 15 on, `usb` too [8]; a phone whose port works as a host [9] | iPhone 15 and later, as a USB-to-Ethernet adapter [10]; the NCM class by an Apple engineer's forum answer alone [11] | Ham's own DHCP; a MAC address with the locally-administered bit clear, so that Linux names it `eth` [7] |
| **Ham by its name**, `ham.local` | not checked | not checked | not checked | from the resolver's update of November 2021, Android 10 on; not over a VPN or mobile data [12] | not checked | mDNS on the network; **the address works everywhere**, told over Bluetooth and on the cable |
| **"open in maps"** from Ham's page | a `geo:` link, opened only where an app takes it | Apple Maps' address, `maps.apple.com` | a `geo:` link, as on Windows | a `geo:` link: the map application [13] | Apple Maps' address | the system told by the browser's user agent |
| **a unit on its cable**, a USB disk in FAT | Windows 10, 11 (`Usbstor.sys`) [5]; FAT32 among its file systems [14] | MS-DOS (FAT) [15] | the kernel's `usb-storage` and `vfat` | 6.0 on, a USB disk as portable storage [16]; a phone whose port works as a host [9] | iPhone 15 and later [10], FAT among its formats [17] | the record as files; CSV, GPX and ULog made by Ham's page |
| **Ham's own firmware**, and a unit's when the radio does not serve: **on the cable**, MCUboot's serial recovery (USB CDC-ACM), from Ham's page by Web Serial or from a computer's SMP client | Chrome 89, Edge 89, Opera 75, Firefox 151 [1]; `Usbser.sys`, loaded by itself [5] | Chrome 89, Edge 89, Opera 75, Firefox 151 [1]; not Safari; the port's driver not checked by an Apple page | Chrome 89, Opera 75, Firefox 151 [1]; the kernel's `cdc-acm`, the user in the port's group, `dialout` by systemd's rules [22] | Chrome 148, Samsung Internet 31 [1], over USB untried; not Firefox; a phone whose port works as a host [9] | **no:** Safari has no Web Serial and a browser there is built on its engine [1, 2]; the phones' SMP application speaks Bluetooth alone [18] | Ham's page opened as a file or from the project's pages, a secure page [4], Ham serving plain HTTP; Ham restarted into its recovery from its page, its cable in, else it refuses; or an SMP client on a computer: AuTerm, mcumgr-client, smpmgr or mcumgr-toolkit [18], or the Go `mcumgr` the pages use |
| **the first firmware, through the SWD pads** | Windows 11 x64; Windows 10 at Nordic's lowest tier [19] | macOS 15; 13, 14 and 26 at the lowest tier [19] | Ubuntu 24.04 x64; 22.04 at the middle tier [19] | — | — | an SWD probe and Nordic's nRF Util |

## Why not elsewhere

- **Ham's Wi-Fi by Bluetooth on an iPhone:** Safari has no Web Bluetooth, and a browser on an
  iPhone is built on Safari's engine, unless Apple allows it another in the EU or Japan [1, 2].
  Bluefy adds Web Bluetooth for secure pages [3] and is untried; an iPhone takes the cable.
- **The cable on Windows 10:** Microsoft lists its CDC-NCM driver for Windows 11 alone [5]; Windows
  10 has Bluetooth's way, from Chrome or Edge.
- **The cable on Android before 13:** not checked; Android takes a wired network by the
  interface's name, and the names it takes are documented from 13 on [8].
- **The cable on an iPhone before 15:** those have Lightning, not USB-C, and Apple's page names
  the USB devices for the iPhone 15 and later [10]; an adapter for Lightning is not checked.
- **`ham.local` where it is not checked:** a system that does not resolve the name still reaches
  Ham by its address, which the setting-up page shows and the cable fixes at 192.168.7.1.
- **Ham's firmware on an iPhone or an iPad:** Ham takes a new one over its cable alone, on MCUboot's
  serial port; Safari has no Web Serial, a browser on an iPhone is built on Safari's engine [1, 2],
  and the phones' SMP application speaks Bluetooth alone [18]. An Android phone or a computer
  serves it. A unit's firmware goes by radio through Ham's page, from an iPhone too.
- **Ham's firmware from the page Ham serves:** Web Serial asks for a secure page [4], and Ham serves
  plain HTTP; its page restarts it into the recovery, and the image goes from the same page opened
  as a file or from the project's pages. Chrome on Android opening a file as a secure page is
  untried; the project's pages, on GitHub Pages once switched on, are secure by HTTPS [4].

## Building and testing

| what | where | what it needs | tried |
|---|---|---|---|
| the firmware of Baker, Able and Ham | Windows 11 x64, macOS 26 ARM64, Ubuntu 24.04 LTS x64 [20] | the nRF Connect SDK v3.4.0, NIC-SDK | built on Linux |
| the host tests, `make test` in `firmware/` and `ham/` | a computer with a C11 compiler | OpenSSL's libcrypto, NIC-SDK beside | Linux, GCC 13 |
| the page tests, `ham/tests/test_page.js`, `test_setup.js` | a computer | Node, Playwright with its Chromium | Linux, Node 22 |
| the Python tools, `tools/`, `calc/`, `firmware/tests/` | a computer | Python 3.7 or later by vermin 1.6 [21]; NIC-SDK's `muf.py` | Linux, Python 3.13 |

## Sources

1. MDN's browser compatibility data 8.1.14
   ([github.com/mdn/browser-compat-data](https://github.com/mdn/browser-compat-data)): the page
   by `webassembly.api.instantiate_static`, `api.PointerEvent`, `javascript.builtins.Array.flatMap`,
   `api.TextDecoder`, its spacing by `css.properties.gap.flex_context`; the setting-up page by
   `api.Bluetooth` ("Linux support is not enabled by default"),
   `api.BluetoothRemoteGATTCharacteristic.writeValueWithResponse`; Web Serial by `api.Serial`.
2. Apple, App Review Guidelines, 2.5.6
   ([developer.apple.com](https://developer.apple.com/app-store/review/guidelines/)).
3. Bluefy – Web BLE Browser, App Store: iOS 12.0 or later, Web Bluetooth for HTTPS sites
   ([apps.apple.com](https://apps.apple.com/us/app/bluefy-web-ble-browser/id1492822055)).
4. MDN, Secure contexts: `https` and `file` URLs are secure
   ([developer.mozilla.org](https://developer.mozilla.org/en-US/docs/Web/Security/Secure_Contexts)).
5. Microsoft, USB device class drivers included in Windows
   ([learn.microsoft.com](https://learn.microsoft.com/en-us/windows-hardware/drivers/usbcon/supported-usb-classes)).
6. Third parties, not Apple: SEGGER, emUSB-Device CDC-NCM
   ([segger.com](https://segger.com/products/connectivity/emusb-device/add-ons/cdc-ncm-class));
   Audinate, USB Ethernet adaptors for macOS
   ([audinate.com](https://www.audinate.com/learning/faqs/dvs-usb-ethernet-adaptor-choice-for-macos-systems)).
7. Linux, `drivers/net/usb/cdc_ncm.c` and `usbnet.c`: the name `eth` unless the address is zero or
   locally administered
   ([github.com/torvalds/linux](https://github.com/torvalds/linux/blob/master/drivers/net/usb/usbnet.c)).
8. Android, `EthernetTracker.java`: the interfaces taken, `eth\d+` on 13 and 14, `(usb|eth)\d+`
   from 15 ([android.googlesource.com](https://android.googlesource.com/platform/packages/modules/Connectivity/+/refs/heads/main/service-t/src/com/android/server/ethernet/EthernetTracker.java));
   the common kernel builds `cdc_ncm`, `usb-storage` and `vfat`
   ([gki_defconfig](https://android.googlesource.com/kernel/common/+/refs/heads/android15-6.6/arch/arm64/configs/gki_defconfig)).
9. Android 15 Compatibility Definition, 7.7.2, USB host mode: "if device implementations include
   a USB port supporting host mode"
   ([source.android.com](https://source.android.com/docs/compatibility/15/android-15-cdd)).
10. Apple, Charge and connect with the USB-C connector on your iPhone: iPhone 15 and later,
    external storage devices, USB to Ethernet adapters
    ([support.apple.com](https://support.apple.com/en-us/105099)).
11. Apple Developer Forums, thread 802640
    ([developer.apple.com](https://developer.apple.com/forums/thread/802640)): an engineer's
    answer, not a document.
12. Android, DNS Resolver: `.local` names by mDNS through `getaddrinfo`
    ([source.android.com](https://source.android.com/docs/core/ota/modular-system/dns-resolver)).
13. Android, Common intents, Maps: `geo:latitude,longitude`
    ([developer.android.com](https://developer.android.com/guide/components/intents-common)).
14. Microsoft, File system functionality comparison: NTFS, exFAT, UDF and FAT32
    ([learn.microsoft.com](https://learn.microsoft.com/en-us/windows/win32/fileio/filesystem-functionality-comparison)).
15. Apple, Disk Utility User Guide, File system formats: MS-DOS (FAT) and ExFAT
    ([support.apple.com](https://support.apple.com/guide/disk-utility/file-system-formats-dsku19ed921c/mac)).
16. Android, Storage: "Android 6.0 added USB support" as portable storage
    ([source.android.com](https://source.android.com/docs/core/storage)).
17. Apple, iPhone User Guide, external storage devices: APFS, HFS+, exFAT, FAT32 or FAT
    ([support.apple.com](https://support.apple.com/guide/iphone/external-storage-devices-iph95baac91f/ios)).
18. Zephyr, MCUmgr, its list of tools and libraries: nRF Connect Device Manager on Android and iOS
    over Bluetooth; the others on a computer
    ([docs.zephyrproject.org](https://docs.zephyrproject.org/latest/services/device_mgmt/mcumgr.html)).
19. Nordic, nRF Connect SDK v3.4.0, *Requirements reference*, "Supported operating systems
    (proprietary tools)", Tier 1 to 3.
20. The same, "Supported operating systems (firmware)".
21. The lowest Python by the code's syntax and library
    ([pypi.org/project/vermin](https://pypi.org/project/vermin/)).
22. systemd, `rules.d/50-udev-default.rules.in`: `tty[A-Z]*[0-9]`, `ttyACM0` among them, given the
    group `dialout`
    ([github.com/systemd/systemd](https://github.com/systemd/systemd/blob/main/rules.d/50-udev-default.rules.in)).

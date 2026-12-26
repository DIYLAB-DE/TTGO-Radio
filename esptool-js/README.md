# esptool-js

Unchanged files from the npm packages `esptool-js` 0.7.1 by Espressif Systems, source [espressif/esptool-js](https://github.com/espressif/esptool-js), and `pako` 2.1.0, source [nodeca/pako](https://github.com/nodeca/pako). The web flasher uses them to talk to the ESP32 through the browser.

| File | Origin | SHA-256 |
| --- | --- | --- |
| `bundle.js` | `package/bundle.js` from esptool-js | `d6a4b0b7c9b747a7370cfa976164a962f56332d5faa7c3b45cdb95a2a8b1d456` |
| `LICENSE` | `package/LICENSE` from esptool-js (Apache License 2.0) | `1c25f29242785d63e9adb0be7fdc137551dfbbc0756b622fcd26d9cd7de3a4f3` |
| `pako-LICENSE` | `package/LICENSE` from pako (MIT) | `a04665b3b2de56c66730c1f720f528175739e4104f79073614aa611da1e85539` |
| `pako-zlib-LICENSE` | `package/lib/zlib/README` from pako (Zlib, for the part ported from zlib) | `d8b499598e43d755ea8918448128259ff01820c50d94d5a48c8883d0a594ddb1` |

- `bundle.js` is a single ES module. It contains pako and the helper programs from Espressif that run in the memory of the chip while data is transferred.
- Archive of the package: `https://registry.npmjs.org/esptool-js/-/esptool-js-0.7.1.tgz`, checksum of the registry `sha512-vw1isT5ROHgpRmMG3y6B81dceeZ7O1WhF1x05qFbAlH8N0N/pOQqODzJLA+36lCbOXCw06iA4CWctyrQQ7VeSA==`.
- Nothing in this folder is edited. A new version replaces the files, this table and `BUNDLE_SHA256` in `tools/webflasher/webflasher.py`. After that, check `webflasher/device.js` against the new interface and test it on a board.

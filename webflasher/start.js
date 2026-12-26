/** Entry point of the page: connects the interface with the real board. The simulation replaces only this file. */

import { browserHint, connectDevice } from "./device.js";
import { start } from "./flasher.js";

start({ browserHint, connectDevice });

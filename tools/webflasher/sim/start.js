/** Entry point of the simulation: the local server delivers this file as /_sim/start.js instead of webflasher/start.js. Page, sequence and firmware are the real ones, only the board is simulated. */

import { start } from "./flasher.js";
import { createMock } from "./mock.js";

const banner = document.createElement("p");
banner.id = "simulation";
banner.textContent = "SIMULATION: no board is accessed and nothing is transferred.";
banner.style.cssText = "position: sticky; top: 0; margin: 0; padding: 10px; background: #b00020; color: #fff; font-weight: bold; text-align: center";
document.body.prepend(banner);

start(createMock(new URLSearchParams(location.search)));

# How it works

**Language / Sprache: English | [Deutsch](HOW-IT-WORKS.de.md)**

[TTGO-Radio](../README.md) > [Documentation](../README.md#documentation) > How it works

[The problem](#the-problem) | [Overview](#overview) | [Antenna](#one-antenna-for-two-radio-systems) | [Wi-Fi](#getting-into-the-wi-fi) | [Memory](#where-the-memory-goes) | [Path of the sound](#the-path-of-the-sound) | [Stream](#fetching-the-stream) | [Bluetooth source](#the-radio-as-a-bluetooth-source) | [Two clocks](#two-clocks) | [Decoder](#the-decoder-only-when-it-is-needed) | [Memory in one piece](#memory-in-one-piece) | [Changing stations](#changing-stations-without-tidying-up) | [Radio trouble](#when-the-radio-link-stalls) | [Hidden reserves](#hidden-reserves) | [Web interface](#a-web-interface-without-extras) | [Display](#a-display-without-a-picture-memory) | [https and AAC](#why-https-and-aac-do-not-work) | [Measured values](#measured-values)

## The problem

An internet radio with Bluetooth output has to do four things at the same time:

1. receive an MP3 stream over **Wi-Fi**, without a break,
2. **decode** the MP3 data into sound,
3. send this sound over **Bluetooth**, in an even rhythm,
4. on the side, serve a **web interface**, a display and two buttons.

A phone does this without effort, but it has several gigabytes of memory. The ESP32 on the T-Display has 520 KB. Many boards with this chip carry an additional memory chip of several megabytes (PSRAM). The T-Display does not have one.

The computing power is not the difficulty. During playback the decoder takes up about a fifth of one of the two processor cores, and both are idle for more than half of the time. The bottleneck is **memory**, and right after it the **one antenna** that Wi-Fi and Bluetooth have to share. Nearly everything on this page is about getting by with little memory without the sound noticing.

> In the text, 1 KB is 1,024 bytes. **Measured** means read off on the board. **Calculated** means derived from sizes in the source code. Statements about the inside of the Bluetooth stack come from the source code of ESP-IDF 5.5.5, the framework from Espressif on which the radio is built.

## Overview

```mermaid
flowchart TB
    BTN[Two buttons] --> CTL
    WEB[Web interface] --> CTL
    KEY[Keys on the speaker] --> CTL
    CON[Serial console] --> CTL
    CTL["Controller<br>one task decides"]
    CTL --> RAD["Radio<br>stream, buffers, decoder"]
    CTL --> BT["Bluetooth<br>speaker, volume"]
    CTL --> NET["Wi-Fi<br>home network or setup"]
    CTL --> UI[Display]
    CTL --> SET["Stored values<br>and station list"]
    RAD -->|sound| BT
```

There are four ways to operate the radio, but only one place that changes its state. Buttons, web interface, speaker keys and console only drop off messages such as "next station" or "volume 9". A single task, the controller, processes them one after the other. This way two sources can never change the same thing at the same moment, and none of them needs its own logic.

The work is split between the two processor cores. Wi-Fi and Bluetooth run on core 0. Fetching the stream, decoding and the controller run on core 1.

## One antenna for two radio systems

Wi-Fi and Bluetooth both use the band at 2.4 GHz. The ESP32 has only one radio unit and one antenna for them. It can therefore not serve both at the same moment, it switches back and forth very quickly. A part of Espressif's Wi-Fi and Bluetooth libraries distributes the time.

This has consequences:

- **Each side only gets a part of the time.** What is not received in the meantime has to be sent again.
- **Trouble on one side affects the other.** If the headphones are at the edge of their range, Bluetooth repeats its packets and takes up more of the antenna.
- **A search for networks interrupts the sound.** To search, the antenna has to listen on other channels. Measured, the reserve of the radio ran empty in five out of five searches during playback, afterwards it continued by itself. The radio therefore only searches when you ask it to in the web interface.

No program can remove this limit. It can only make sure that short gaps are bridged and that longer ones cause no damage.

## Getting into the Wi-Fi

When it is switched on, the radio checks whether it knows a network.

**If it does**, it joins as an ordinary device under the name `ttgo-radio`. It searches all channels and picks the access point with the strongest signal, which matters in a house with several access points of the same name. If the connection is lost, it tries again after three seconds, as often as necessary. Playback waits for that long and then continues by itself.

**If it does not**, it becomes an access point itself, with the name **TTGO-Radio**. The ESP32 can be an access point and a device in another network at the same time, and the setup needs both: your phone stays connected to the radio while the radio searches for networks and tries out the password.

```mermaid
sequenceDiagram
    participant P as Phone
    participant R as Radio
    participant H as Home network
    P->>R: joins "TTGO-Radio", opens 192.168.4.1
    R->>H: searches for networks
    R-->>P: page with up to 12 networks
    P->>R: network and password
    R->>H: up to three attempts to join
    alt joined
        H-->>R: address in the home network
        Note over R: shows the address for 8 seconds,<br>then closes its own Wi-Fi
    else not joined
        Note over R: says so on the display,<br>its own Wi-Fi stays open
    end
```

During the setup nothing plays, so the memory for decoder and audio packets is available for the two networks. The credentials are stored by Espressif's Wi-Fi driver. The radio passes the password on and then clears the buffer in which it arrived.

**Speed is traded for memory.** A station with 128 kbit/s delivers 16 KB per second (calculated), far less than Wi-Fi can carry. The driver therefore gets the smallest buffers that Espressif's documentation allows: four fixed and up to eight additional ones for receiving, up to eight for sending. Combining several packets into one large one, which makes Wi-Fi fast, is switched off, and so is the newer network protocol IPv6. The receive path runs from the flash, because the 128 KB for fast program parts are not large enough for all the speed optimisations of Wi-Fi and Bluetooth.

## Where the memory goes

520 KB sound like enough for a radio. But most of it is already taken before the first program line of the radio has run:

| Part | Size | Origin of the number |
|---|---:|---|
| Total memory of the ESP32 | 520 KB | data sheet |
| Cache for program code from the flash | 64 KB | Espressif documentation |
| Area for program parts that must not run from the flash | 128 KB, 123.3 KB of it used | build output |
| Fixed area for the Bluetooth hardware | 54.8 KB | build output |
| Fixed variables of all program parts | 49.4 KB | build output |
| Small areas of the chip and the operating system | about 10 KB | calculated as the remainder |
| **Free at the start of the radio** | **213.7 KB** | measured |

Then one part after another starts and takes its share. This is a record of one start:

| After this step | Free | Used by the step |
|---|---:|---:|
| Start of the program | 213.7 KB | |
| Sound buffers and display | 181.0 KB | 32.7 KB |
| Bluetooth | 137.1 KB | 43.9 KB |
| Wi-Fi | 100.7 KB | 36.4 KB |
| Controller, web server, console | 83.0 KB | 17.7 KB |

These 83 KB have to be enough for everything that is still missing: the decoder, the connection to the station, the data packets in transit in both radio systems and every request to the web interface. During playback, 27 to 46 KB are free, usually 39 KB. In short moments it is much less, and those moments decide whether the radio runs stably.

For comparison: one second of finished sound in the format Bluetooth expects is 172 KB in size (44,100 samples, two channels, two bytes each). It would not even fit into the free memory once.

## The path of the sound

```mermaid
flowchart TB
    ST[Station] -->|MP3 over Wi-Fi| NT["Network task<br>core 1"]
    NT --> B1[("MP3 buffer<br>8 KB, 0.5 s")]
    B1 --> DT["Decoder task<br>core 1"]
    DT --> B2[("Sound buffer<br>9 KB, 52 ms")]
    B2 --> BS["Bluetooth stack<br>core 0"]
    BS -->|packets over the air| SP[Speaker]
```

1. The **network task** connects to the station, follows redirects, reads playlists and separates the song titles from the sound data. It puts the MP3 data into the first buffer.
2. The **MP3 buffer** holds 8 KB. At 128 kbit/s this is half a second of music, at 192 kbit/s a third. It bridges gaps in Wi-Fi reception.
3. The **decoder task** takes the MP3 data in small pieces of 256 bytes, turns them into sound and converts every sample rate from 8 to 48 kHz to the 44.1 kHz stereo that is sent over Bluetooth.
4. The **sound buffer** holds 9 KB. That is two MP3 frames or 52 milliseconds.
5. The **Bluetooth stack** fetches the sound there, compresses it again for the transmission and sends it.

The most important decision is where the reserve is. It is **in front of** the decoder, where the music is still compressed. Half a second takes up 8 KB there. Behind the decoder the same half second would be eleven times as large, around 86 KB (calculated).

Even these 8 KB are the result of a trade-off. A buffer of 16 KB would bridge a whole second. It was tried: with it, after less than three minutes only 224 bytes of memory were free, and playback stood still. Half a second of reserve in a radio that keeps running is better than a full second in one that stops.

After a station change the radio first fills two thirds of the MP3 buffer, about a third of a second at 128 kbit/s. Only then does the sound start. This is the short **Loading...** on the display.

## Fetching the stream

To the radio, a station is an address. Between this address and the first MP3 data there are a few steps, and a small stream client written for this radio takes care of them:

1. **Connect and request.** The radio requests the address over HTTP, just as a browser requests a page. In one additional line it asks the station to send the song titles as well. If the connection is not up after 8 seconds, it gives up this attempt.
2. **Follow the trail.** Many addresses do not lead to the music, but to a redirect or to a playlist (`.m3u`, `.pls`) that contains the real address. The radio follows them, up to six addresses in a row.
3. **Check the format.** The station names the type of its data before the data itself. If it is not MP3, the radio rejects the station with a message before any sound data gets into the buffer.
4. **Take out the titles.** The song titles are in the middle of the music. At the start the station says after how many bytes a title block follows each time. The first byte of the block states its length, and it is usually zero because the song has not changed. The radio has to count exactly. If it were one byte off, the title would end up in the decoder and the music in the title.
5. **Remove the packaging.** Some servers cut the stream into pieces and write the length in front of each one. These lengths are taken out as well.

All this works with a receive buffer of 1 KB. The network task never waits for data longer than half a second at a time, then it checks whether there is a new order. If nothing arrives for 12 seconds, it closes the connection and connects again. In a test with ten stations of the built-in list, playback started after 0.9 to 3.0 seconds (measured).

## The radio as a Bluetooth source

Bluetooth knows two roles for music. The **sink** receives and plays: speakers, headphones, car radios. The **source** sends, and usually that is a phone. The radio takes the place of the phone. This is more than the opposite direction, because it is the source that searches, calls, compresses the sound and keeps the rhythm.

**Searching and pairing.** On request the radio searches for about ten seconds (calculated from the set value). It only lists devices that describe themselves as audio devices, eight at most. When you choose one, both exchange keys and recognise each other from then on. The radio has neither a keyboard nor a number to show, so it pairs without a confirmation. If an old device asks for a number, it answers 0000. The radio only uses classic Bluetooth. The part for Bluetooth Low Energy is not needed for music, and its memory is given back at the start.

**Connecting.** The path from switching on to the first sound:

```mermaid
sequenceDiagram
    participant R as Radio
    participant S as Speaker
    Note over R: 2 seconds after the start
    R->>S: call, 15 seconds at most
    S-->>R: radio link, then audio connection
    R->>S: open the audio channel
    S-->>R: open
    Note over R,S: 1 second of silence is sent,<br>until the link has settled
    Note over R: allocates the decoder,<br>fetches the station
    loop about every 30 ms
        R->>S: 2 to 3 audio packets
    end
    S-->>R: keys and volume, at any time
```

After a restart the connection was usually up after 6 to 7 seconds (measured), or after 21 seconds if the first call remained unanswered.

**Who calls whom?** Many speakers call the device they were last connected to when they are switched on. If the radio calls at the same moment, the two calls can block each other. In one case the radio did not get through for more than four minutes, although the speaker was switched on. The most likely cause was such a collision, it has not been proven. Since then there have been clear rules. While it is calling, the radio does not accept a call. After a failed attempt it stays quiet for 8 seconds, so that the speaker has its turn. If the speaker calls, it gets 8 seconds to finish. When a speaker was switched off and on again five times, it connected by itself each time, and the sound was back after 4 to 17 seconds (measured).

**Compressing a second time.** Bluetooth does not send the finished sound as it is, but compressed, and the format that every Bluetooth speaker understands is called SBC. The Bluetooth stack therefore compresses the sound again, in small frames of 128 samples, 344 of them per second. SBC is simpler than MP3 and needs more data for it: the source code of ESP-IDF aims at 328 kbit/s, two and a half times as much as an MP3 stream of 128 kbit/s. This figure comes from the source code and has not been measured on the board. The one antenna therefore handles every second of music twice, small when it comes in and larger when it goes out.

**Volume and keys.** Next to the sound there is a second channel for control. If the speaker permits it, the radio sets the volume of the speaker itself and sends the sound at full level. For this it spreads its 20 steps over the range from 0 to 127 that Bluetooth uses. It relies on this only after the speaker has confirmed a volume. If the confirmation does not come even after three attempts, the radio lowers the sound itself. When you change the volume on the speaker, the radio adopts it. The keys for play, pause, stop, next and previous arrive as messages at the controller, just like the two buttons.

## Two clocks

The station sends its music at the pace of its own clock. Bluetooth takes the sound at the pace of another one: about every 30 milliseconds the stack fetches the next piece, 176,400 bytes in every second. The two clocks know nothing of each other. So who sets the pace?

**Bluetooth does.** The chain is pulled from behind, not pushed from the front:

- The Bluetooth stack takes sound from the sound buffer when it needs it. The function for this never waits. If something is missing, it returns silence, and the radio counts a gap. Waiting would block the whole Bluetooth stack.
- When there is space in the sound buffer, the decoder task continues. If it is full, the task waits.
- When there is space in the MP3 buffer, the network task continues. If it is full, it no longer reads from the network.
- Then the receive window of the connection fills up, 5,760 bytes in size, and the network protocol TCP tells the station to wait.

In this way the pace of Bluetooth travels back through all stages to the station, without any part having to measure time or adjust a speed. The radio never holds more data than fits into its buffers.

In the other direction the reserve helps. If no data arrives for 300 milliseconds, the radio stops the sound, collects two thirds of the buffer again and continues. In the longest recorded tests, 24 and 40 minutes with one station each, this was not necessary even once.

## The decoder only when it is needed

MP3 divides music into frames of 1,152 samples per channel. At 44.1 kHz that is 26 milliseconds. The decoder, Helix, takes one frame after another and calculates the sound from it, with whole numbers only. After that the radio brings everything into the same form: mono becomes stereo, and other sample rates are converted to 44.1 kHz. In the same pass it notes the loudest value for the level meter and lowers the volume if the speaker cannot do that itself.

The MP3 decoder is the largest single user of memory: 30,472 bytes, almost 30 KB (calculated). It is only allocated while something is playing. When playback is stopped, about 79 KB are free, during playback usually 39 KB.

It gets interesting when a station fails. The radio then tries again, first after half a second, later after 2, 5 and 15 seconds. During short waits of up to two seconds the decoder stays, so that playback can continue immediately. During longer waits its memory is released. After a station has been rejected because it does not send MP3, this makes a measured difference of 41,108 to 72,676 free bytes.

## Memory in one piece

The sum of the free memory is only half the truth. A block of memory has to be available **in one piece**. The free memory of the ESP32 already consists of five separate areas at the start, of 7, 14, 16, 87 and 111 KB. During operation, parts are allocated and released again and again, which leaves holes, like in a car park where there is space for three cars in total but not for one bus.

These are the pieces that matter:

| What for | Size in one piece | Origin of the number |
|---|---:|---|
| MP3 buffer and sound buffer | 8 and 9 KB | source code |
| largest part of the decoder | 8,708 bytes | calculated |
| one audio packet for Bluetooth | 4,112 bytes | IDF source code |
| one receive buffer for Wi-Fi | 1,696 bytes | measured |
| encryption for https | 13.3 to 14.5 KB | measured |

In a phase with radio trouble, 13 KB were free in total, but the largest piece measured only 3.4 to 6.8 KB. In 20 cases the Bluetooth stack did not get the 4 KB for its next packet although three times that amount was free.

The radio therefore follows a few rules:

- **Large buffers come first.** They are allocated once at the start, before Bluetooth and Wi-Fi, and never change their size.
- **No allocation in the path of the sound.** Once a station is playing, network task, decoder and Bluetooth interface work with what they already have.
- **The decoder waits for calm.** Right after the connection to the speaker is opened, packets pile up for a short time. If the decoder was allocated at that moment, the free memory fell to 2 KB. Today playback starts one second later. Together with the brake described below, at least 10.8 KB stayed free in four starts.

## Changing stations without tidying up

When you change the station, four things are in progress: a network connection is open, data is on its way, the decoder is in the middle of a frame, and Bluetooth goes on fetching sound. The obvious way would be to end both tasks and start new ones. That is risky. A task that is ended from outside leaves behind what it was holding: memory, an open connection, a lock that nobody opens any more.

The radio uses **generations** instead. Every order has a number.

```mermaid
sequenceDiagram
    participant C as Controller
    participant N as Network task
    participant D as Decoder task
    C->>N: new address, order 8
    Note over N: was working on order 7,<br>closes its connection itself
    N->>D: empty the MP3 buffer, start afresh
    D-->>N: done
    Note over N: connects to the new station
    N->>D: MP3 data through the buffer
```

The controller only stores the new address and increases the number. It does not wait. The network task compares its number with the current one at every step. If they differ, its work is out of date. It ends the connection itself and in an orderly way, has the decoder task empty the buffer and starts with the new address. Both tasks live from switching on to switching off. Neither of them is ever deleted, so nothing can be left behind.

This also works if you press the button ten times quickly. Only the last number counts.

## When the radio link stalls

The hardest case is not the start and not the station change, but a walk through the house with headphones on. The Bluetooth signal gets weaker, packets have to be repeated, and at some point nothing gets through any more. The station continues to send in the meantime.

**What fills up the memory.** The Bluetooth stack produces packets at a fixed rhythm, whether they get through or not. It requests 4,112 bytes for each one, although no more than 1,008 bytes of content fit into it. If the packets are not sent, it queues them, up to 27 of them. That would be 108 KB, more than is free. In addition there are the receive buffers of the Wi-Fi, up to eight of 1,696 bytes each, together 13.3 KB. A recording of every single memory block during such a walk showed that these two and a few blocks of the network account for the entire growth.

**The brake.** Every time the Bluetooth stack wants sound, the radio first checks two things:

- Are more than three audio packets already in memory?
- Are less than 12 KB of memory free?

If one of them is true, it returns nothing. The stack then creates no packet in this cycle and gives the memory it had reserved back immediately. Its queue stops growing. The stack does not report how many packets it is holding. The radio counts them itself: it watches all memory requests and recognises the packets by their size of 4,112 bytes.

The limit of three is measured, not guessed. In normal operation about ten small sound frames are due every 30 milliseconds, that is two to three packets. With a limit of two, the stack fetched sound only 333 times per second instead of 344 times. That is three percent less than real time, so the sound would have dropped out regularly.

**What it achieved.** Lowest free memory while headphones were carried into the cellar and back, measured on three occasions:

| Version | Lowest free memory |
|---|---:|
| brake only by free memory | 2.9 KB |
| in addition the limit of three packets | 4.3 KB |
| in addition the savings from the next section | 15.1 KB |

During the stall the sound is missing, no program can change that. But the radio does not crash, keeps the connection in most cases and plays on as soon as the link is up again.

## Hidden reserves

### The slow memory for sleep

The ESP32 has another 8 KB of memory that does not appear in the 520 KB. It belongs to the clock unit (RTC) and is meant to keep a few values while the chip sleeps. The radio never sleeps, so this area is free. But it is slow: one access takes about 0.7 microseconds, 171 processor cycles, where normal memory needs a few.

For sound data this would be out of the question. For texts it does not matter. Station names, song titles, addresses, the lists of Bluetooth devices, the content of the display and the answer buffer of the web server are therefore stored there. 8,064 of 8,168 bytes are in use. In the normal memory this freed about 5 KB permanently and, calculated, another 2.5 KB during playback. The price: building up the picture takes 1.5 to 2.6 milliseconds on average instead of 1.0 to 1.9.

### The station list stays in the flash

70 stations with name, short name and address can take up almost 24 KB. An earlier version loaded the list into memory, and saving it needed a second copy. Now the list stays where it is stored. The ESP32 can show a part of the flash as if it were memory, and the radio reads names and addresses directly from there. The list takes up no memory at all.

Saving is more delicate, because flash can only be erased in blocks of 4 KB, and both processor cores stand still for about 50 milliseconds while that happens. The radio does it this way:

- There is space for two complete lists. The new one is always written to the free place, line by line through a small buffer of 512 bytes.
- The header with a checksum comes last. Until then the old list is valid. If the power fails in between, nothing is lost.
- After each erased block the radio pauses for 100 milliseconds, so that the sound can catch up. Editing a single station caused no gap in six attempts. With the largest possible list, up to 45 short gaps were counted.

## A web interface without extras

The web interface is a single page of 47 KB without external files. It is part of the program in the flash and is sent directly from there. Everything that can be done in the browser is done in the browser: sorting, searching, translating, checking an imported file and creating the export.

Usually such an interface exchanges data in the JSON format with the help of a library that builds up the whole answer in memory first. The radio writes its short answers directly into a buffer of 1.5 KB that all requests share. What is longer never exists in memory as a whole: the page and the station list go straight from the flash into the network, and an imported list is written to the flash piece by piece as it arrives.

### From a click to the sound

A click on **next station** sends a short command to the radio. The web server does not carry it out itself. It passes it to the controller as a message, just as the buttons do, and answers immediately. The page then asks for the state of the radio, 150 milliseconds after a click and otherwise every two seconds. This is why it also shows what was changed on the device or on the speaker. The paths and commands are listed under [Development](DEVELOPMENT.md#interface-of-the-web-interface), they can also be used by your own programs.

### Several visitors at once

The web server is a single task that answers one request after another and keeps no more than three connections open. If a fourth one arrives, it closes the one that has been unused for longest. That is less convenient than with a large server, but it limits what a visitor can cost. Every connection can hold up to 5,760 bytes that have been sent but not yet confirmed, with three connections that is 17 KB (calculated). Several requests at the same time are therefore still the most demanding case in daily use: they brought the free memory down to 8.1 KB.

A visitor who is too slow must not block the others for ever either. The server waits no longer than 30 seconds until the content of a request has arrived completely. In a test with a request that only trickled in, it gave up after this time and then answered again.

### Who may change something

The web interface has no password, so everyone in the home network can operate the radio. One thing is blocked nevertheless. Without protection, any web page from the internet that is open in your browser could secretly send commands to the radio. The browser states with every change which page it comes from. The radio compares this with its own address and rejects foreign pages.

If two people edit the station list at the same time, the slower one does not overwrite the faster one. Every version of the list has a number. If the number of a change is out of date, the radio rejects it, and the page offers to load the list again.

## A display without a picture memory

A complete picture of the display has 240 x 135 pixels with 2 bytes each, that is 63.3 KB (calculated). It is common to keep such a picture in memory and transfer it as a whole. Here it would take up three quarters of what is left after the start.

The radio only has a strip of four rows, 1,920 bytes. It draws every field strip by strip, background and text in one go, and sends each strip to the display immediately. For every area it remembers a checksum of what was drawn last. If nothing has changed, nothing is transferred. If the title of the song changes, only the title line is redrawn. That is also the reason why the display has no animations. Only the level meter moves, and there only the bars that change are drawn.

**The screenshot** has the same problem in reverse: there is no picture in memory that could be sent. The radio therefore reads it back from the display itself, whose controller chip has its own picture memory. Three rows at a time are fetched and sent on to the browser, which makes a PNG file out of them. Between the blocks the radio watches the free memory and waits if it becomes scarce, because the sound has priority. The picture is therefore not a copy of what the program wanted to draw, but what is really on the display.

## Why https and AAC do not work

**https** is built in, but unreliable. For an encrypted connection the radio has to receive data in complete encrypted records before it can read them. During playback this needs a block of 13.3 to 14.5 KB in one piece again and again. Even if that much is free in total, it is often not available in one piece. In a test with one station, the sound started after 5.4 seconds and then broke off every few seconds. When six such stations were tried one after the other, five started, the free memory fell to 3.7 KB, and the radio lost the Wi-Fi for a moment.

The radio does not reject such stations, but they are no pleasure to listen to. In the built-in list only one has an address with https. Many stations can also be reached under `http://`.

**AAC** would need a second decoder. In this chip it would have to share the space with the network and Bluetooth, and an AAC decoder needs more memory than the MP3 decoder, which already takes 30 KB. That is why it was not built in. This is an assessment and not a measurement, an AAC decoder has not been tried on this board. The radio rejects such stations with a clear message instead of falling silent.

## Measured values

All values are from the board, during playback of stations with 128 kbit/s unless stated otherwise. They come from single measurements with one speaker and one pair of headphones and vary with the station, the reception and the devices.

| State | Free | Lowest value |
|---|---:|---:|
| Wi-Fi setup, nothing playing | 70 to 73 KB | 56 KB |
| Playback stopped | 79.5 KB | not measured |
| Playback, first minutes after the start | 27 to 46 KB, usually 39 KB | 23.1 KB |
| Playback for 12 minutes with 16 station changes | 27 to 46 KB, usually 39 KB | 9.3 KB |
| Loading the web interface during playback | not measured | 12.3 to 17.3 KB |
| Several requests to the web interface at the same time | not measured | 8.1 KB |
| Screenshot during playback | not measured | 13.5 KB |
| Bluetooth link stalling for 63 seconds | 20 to 43 KB | 15.1 KB |
| Six https stations one after the other | not measured | 3.7 KB |

The lines come from different days and versions of the firmware. The lowest values can therefore only be compared roughly with each other.

| Task | Share of one processor core during playback |
|---|---:|
| Decoder | 19 % |
| Bluetooth stack, two tasks | 12 % and 7 % |
| Wi-Fi | 8 % |
| Bluetooth hardware control | 6 % |
| Idle, core 0 | 59 % |
| Idle, core 1 | 74 % |

You can read off the current values yourself on the [serial console](DEVELOPMENT.md#serial-console): `s` shows the memory, `t` the tasks.

[Back to top](#how-it-works) | [Documentation](../README.md#documentation) | [Development](DEVELOPMENT.md) | [Troubleshooting](TROUBLESHOOTING.md)

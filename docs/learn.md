---
description: Start here to learn how driver-fdo2 works, from the chip to your code, one step at a time.
---

# Learn the FDO2 driver

Start here: what the FDO2 does, how the driver is built, one call followed step by step, and the pages to read next.

## The chip in one paragraph

<!-- generated: chip-summary -->
The **FDO2** is an optical oxygen sensor module with a UART: it excites a sensor dye with red light, measures the
luminescence that oxygen quenches, and reports the oxygen partial pressure with its temperature, compensated and factory
calibrated (1 Introduction, [p.
4](https://www.pyroscience.com/en/products/all-meters/fdo2-g2?file=files/website_data/Downloads/Manuals/Meters/Datasheet_FDO2-G2.pdf&cid=24457#page=4)).
<!-- /generated -->

<!-- figure: chip-hero -->
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="diagrams/chip-hero.dark.svg">
  <img src="diagrams/chip-hero.svg"
    alt="Overview of the FDO2, an optical oxygen sensor module with a UART: it excites a sensor dye with red
    light, measures the luminescence that oxygen quenches, and reports the oxygen partial pressure with
    its temperature, compensated and factory calibrated. A MCU talks to it over UART, 3.0 V; it reads
    back Oxygen, Temperature, pressure, humidity. Headline figures: 0 to 1000 hPa typical oxygen partial
    pressure range; < 2 s response time (t63); 3.3 to 5.0 V supply; 19200 baud UART at power-up, 8N1,
    3.0 V.">
</picture>
<!-- /figure -->

[More about the chip](index.md){ .md-button }

## How the driver is built

The driver is three layers, and only one of them is yours. The driver core knows the FDO2: its registers, its timing and
its checks. The port contract names the few functions it needs from your board, and your port class supplies them with
your MCU's SDK. The core never calls an SDK itself, so the same code runs on any MCU and on your computer, where the
tests run against a model of the FDO2.

<!-- figure: driver-layers -->
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="diagrams/driver-layers.dark.svg">
  <img src="diagrams/driver-layers.svg"
    alt="Layer diagram: your application calls the FDO2 core, which sends register reads and writes through
    the UART port contract to the port class you write, which drives the chip; the core and the contract
    are the same on every MCU.">
</picture>
<!-- /figure -->

[Read the architecture](architecture.md){ .md-button }

## Follow one call

One call through the layers: your code calls MeasureOxygen(), the core exchanges frames with the chip through your port
and returns the result to your code. Open **Step through this figure** under the drawing to follow it one message at a
time; the participant each step involves lights up.

<!-- figure: one-call-through-the-layers -->
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="diagrams/one-call-through-the-layers.dark.svg">
  <img src="diagrams/one-call-through-the-layers.svg"
    alt="One call through the layers: your code calls MeasureOxygen(), the core exchanges frames with the
    chip through your port and returns the result to your code.">
</picture>
<!-- /figure -->

## A reading path

Read these in order the first time; each one builds on the one before.

<div class="kb-steps" markdown>

1. **Run it.** [Quickstart](quickstart.md) builds the host example on your computer and shows what a working start looks
   like, before you wire anything.
2. **Wire the chip.** [Hardware](hardware.md) has the pins, the reference circuit and the parts, each tied to the
   datasheet.
3. **See the bytes.** [On the bus](bus.md) shows the frames the driver sends and the timing the chip needs.
4. **Learn the protocol.** [Protocol](protocol.md) explains the messages the device understands.
5. **Understand the layers.** [Architecture](architecture.md) maps each layer to its files and explains the design
   choices.
6. **Know your part.** [Contract](contract.md) lists exactly what your port must do, and what the driver promises in
   return.
7. **Write your port.** [Porting](porting.md) walks through a port for your MCU and how to check it.
8. **Use the API.** [API guide](api-guide.md) shows the calls for each task, with code that compiles.
9. **Fix what goes wrong.** [Troubleshooting](troubleshooting.md) goes from symptom to cause, cheapest check first.

</div>

## How far it has been checked

<span class="kb-badge kb-badge--amber">H0</span>

Level H0: tested against a model of the FDO2 written from its datasheet, not yet checked on a real chip. The [hardware
validation levels](https://kokeb-labs.github.io/principles/#hardware-validation-levels) explain what moves a driver to
the next level.

## Words this site uses

Type a word to filter the list. The [Kokeb Labs glossary](https://kokeb-labs.github.io/learn/glossary/) has the rest.

<div class="kb-filter" data-label="Filter the words" data-placeholder="a word, such as port" markdown>

Config
:   The settings the driver applies to the chip when it starts.

Host model
:   Code that behaves like the FDO2, written from the datasheet, so the tests run on a computer with no hardware.

Port
:   Your class that moves bytes for the driver on your MCU. It is the only part of a driver-fdo2 build that calls your
    SDK.

Port contract
:   The functions your port must have. The compiler checks them, so a missing or wrong one is a build error, not a fault
    on the bench.

Register
:   A numbered location inside the chip that holds a setting or a result. The driver reads and writes them for you.

Release candidate
:   A version tagged before its release. It becomes the release once it has been checked on real hardware.

Result
:   What every driver call returns: the value, or an error code that says what went wrong. The driver never throws.

UART
:   A serial line that sends bytes one after another at an agreed speed, with no shared clock.

</div>

## Where it fits

driver-fdo2 is one of the Kokeb Labs chip drivers. [How the system fits
together](https://kokeb-labs.github.io/learn/system/) shows where drivers sit between your firmware, kb-core and the MCU
ports.

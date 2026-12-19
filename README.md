![All modules](images/banner.png)

## What is this?
These are digital models of [analog computer](https://en.wikipedia.org/wiki/Analog_computer) modules.

## How can I use these?
The modules are a plugin for [VCV Rack](https://vcvrack.com/), which is an open source modular synth with a free version. After installing VCV Rack, choose the correct file in the vcv/dist folder, unpack it, and drop the unpacked AnalogComputer-Folder into the plugins folder of VCV Rack. The modules should appear in the module selection panel after restarting VCV Rack. Plugins for Mac and Windows are untested.

## Motivation
When the first series-produced modular synthesizers were designed in the 1960s, analog computers were used for all kinds of dynamic system modelling — for example in space and aircraft design. The circuits patched on an analog computer behave analogously to the real physics and offered a cheaper alternative to real, material experiments. Robert Moog and Don Buchla, the developers of the most famous analog modular synth systems, both had degrees in physics and were certainly familiar with analog computers. Alan Pearlman, the founder of ARP, ran a successful business producing op-amps — the central electronic building block of analog computers that replaced tubes. Moreover, Buchla designed an integrator for his first modular system, the 155 Dual Integrator; the Dual Slope Generator of the Serge system is also based on two integrators. In general, analog computers and modular synthesizers share the modular approach, programming by patching, and both produce functions over time as output. However, a comprehensive account of the connections between analog computers and early modular synthesizers has yet to be written.

<p align="center">
<img src="images/dampened_spring.png" alt="patch: sine / mass-spring equation" height="285">
</p>

The image shows the solution of a second-order differential equation — equivalent to a damped spring or pendulum, with a decaying sine wave as its solution. This is also the state-variable topology used in the ARP 1047 filter of the 2500 system.

## Modelling notes
This set of VCV Rack modules is modelled on the Compumedic 6F13 analog computer trainer built by Compumedic Sciences Inc. for the US Navy around 1970, where the modular approach is especially visible. The modelled modules allow exploring the possibilities of an analog computer and researching the relationship to modular synthesizers through experimentation.

<div style="display:flex; gap:10px; align-items:flex-start;">
<img src="images/full_computer.png" alt="full computer" height="285">
<img src="images/command_center_replacement.png" alt="replacement modules" height="285">
</div>
Left: A typical setup of the CSI 6F13 replicated. Right: Individual modules derived from the control panel for ease of patching.

## Development status
All modules should be fully functional. Modelling is right now a mixture of ideal behaviour and some modelling of the analog behaviour - i will sort that out later. I am aware of the poor visual design and will fix it. At the moment I am creating a series of patches to explore the possibilities and plan to improve the implementation afterwards. Coding was assisted by Mistral Large 4.

## To-do
- ~~create basic patches showing the general usage of an analog computer~~ [done](patches/0_introducing/introducing.md)
- create patches replicating typical synthesizer modules
- create patches for typical analog computer applications
- create patches replicating specific synthesizer modules with kinship to analog computers
- create some additional modules (variable diode function generator, exp/lin conversion)
- double-check the modelling of the analog circuits, add more options and features
- improve the design

## Known issues
- ~~op amp module scans every cable of the patch every sample~~: the op amp module is the only module with feedback patching, where the one-sample-delay of the vcv-rack-cables could blow up the feedback loop. I fixed the checking for feedback cables for the op amp module - it now only checks if a new cable is patched.
- ~~vcv rack does not load any plugin < 2.0.0~~: I changed version numbering from 0.1.0 to 2.0.0-dev

## Links
- [Manual and schematics of the CSI 6F13](https://www.thecomputerchurch.org/cgi-bin/item-report-main2025.cgi?1970&20250401a#docs_avail)
- Some pictures:
  - [CSI 6F13 Training Analog Computer — Glenn's Computer Museum](https://www.glennsmuseum.com/items/csi_6f13/)
  - [Compumedic Sciences Inc. — DVQ old computers](http://www.dvq.com/oldcomp/analog/csi.htm)
- Bernd Ulmann publishes on analog computers. I read [this book](https://www.degruyterbrill.com/de/document/doi/10.1515/9783110787733/html?srsltid=AY6E960b3_BSWkaMVOQOvM0lj2kalALuZaknOS0NhZA3dEaf2YfdYOQU), an introduction to programming analog computers.

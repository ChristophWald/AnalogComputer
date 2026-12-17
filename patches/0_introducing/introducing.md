## Introducing patches
These patches introduce basic functions of the modules. Some interest in mathematics and/or electronics is necessary. Otherwise I recommend to skip these and just go to the synth patches. Or have a short look at Patch 04 on the bottom before. The vcv patches are in the patches folder of this repository.

### Patch 00a Typical setup with command panel

<div style="display:flex; gap:16px; align-items:flex-start; margin-bottom:32px;">
<div style="width:435px;">
<img src="../../images/full_computer.png" alt="Full computer" width="435">
</div>
<div style="flex:1; min-width:0; max-width:600px;" markdown="1">

This is a typical setup of the computer (without the A/D Converter) as seen on the image on [Glenn's Computer Museum](https://www.glennsmuseum.com/items/csi_6f13/). The command panel combines a set of functionalities like constant voltages, 10-turn-potis, a meter etc. I decided to break the module into individual modules (the big one is still included). Right next to the meter there is a ground jack (of course not functional). On all other modules I removed those. Therefore the red jack numberings are not always complete - I did not renumber them to stay consistent with the manual and schematics.

</div>
</div>

### Patch 00b Individual replacements for the command panel functionalities

<div style="display:flex; gap:16px; align-items:flex-start; margin-bottom:32px;">
<div style="width:332px;">
<img src="../../images/command_center_replacement.png" alt="Command panel" width="332">
</div>
<div style="flex:1; min-width:0; max-width:600px;" markdown="1">

I replaced the command panel by 6 individual modules. 

</div>
</div>

### Patch 01a The function generator and the meter

<div style="display:flex; gap:16px; align-items:flex-start; margin-bottom:32px;">
<div style="width:136px;">
<img src="../../images/voltage_source_function_generator.png" alt="Voltage source / function generator" width="136">
</div>
<div style="flex:1; min-width:0; max-width:600px;" markdown="1">

This is a low frequency oscillator for square and sawtooth waves with adjustable amplitude. The meter has switches to select the voltage range in the bottom row and two inputs to invert the polarity of the measured signal if necessary. This way one could measure the difference of two inputs e.g.

</div>
</div>

### Patch 01b The potentiometers and the component selector

<div style="display:flex; gap:16px; align-items:flex-start; margin-bottom:32px;">
<div style="width:346px;">
<img src="../../images/voltage_source_potis.png" alt="Voltage source potis" width="346">
</div>
<div style="flex:1; min-width:0; max-width:600px;" markdown="1">

The potentiometers have ten turns and are voltage dividers between the lower and upper input. These are normalled to 0 and 10V, so setting them to 5 will give 5 Volts. I changed the behaviour of the button on the poti module to an on/off button, that can be latching or momentary (change it in the context menu). In the patch some experiments are prepatched and you can simply turn the potis on and off to see what happens. The component selector allows to insert resistors and capacitors: patch the signal to the two jacks above. Right click on the jacks below and choose components. Activate them by clicking the black push button. A/B/C and D/E will run parallel. For serial connection just connect the output to another input. (Compare serial and parallel connections with resistors and capacitors and see what happens). 

</div>
</div>

### Patch 02a Repetitive operation module to control integration

<div style="display:flex; gap:16px; align-items:flex-start; margin-bottom:32px;">
<div style="width:284px;">
<img src="../../images/repetitive_operation.png" alt="Repetitive operation" width="284">
</div>
<div style="flex:1; min-width:0; max-width:600px;" markdown="1">

The operational amplifier as patched up here performs integration of a constant. Operational amplifiers are the central electronic component for analog computers and integration is the central mathematical operation these computers excel at. Take notice of the fact that the output of an op amp is always inverted. For correct setup of an operational amplifier, components have to be selected at the input by right clicking - a resistor to set the input gain and a capacitor for the feedback path to control the speed of integration.

The repetitive operation module controls the integration. In operate mode it integrates and the push buttons allow to select the repetition speed of the operation. In manual mode (push button "MAN") the integration is performed once. The process can be frozen by "Hold". To repeat the integration in manual mode, reset it (click in the lower third of the switch). The oscilloscope output can be used for triggering. All integrators and the operational amplifier patched as integrator are normalled to a repetitive operation module present in the patch.

</div>
</div>

### Patch 02b Integration of a square wave

<div style="display:flex; gap:16px; align-items:flex-start; margin-bottom:32px;">
<div style="width:396px;">
<img src="../../images/integrating_a_square.png" alt="Integration of a square wave" width="396">
</div>
<div style="flex:1; min-width:0; max-width:600px;" markdown="1">

For integration of a signal symmetric around 0V the repetitive operation module is not needed, because the adding and subtracting prevent the integrator from going into saturation. However the function generator signals are not exactly symmetric, therefore the component selector adds a capacitor that removes the DC. The integrator module is an op amp already patched up for integration with a capacitor for the feedback path to be chosen by right click and input resistors chosen by selecting an input.

</div>
</div>

### Patch 03 Math on constants

<div style="display:flex; gap:16px; align-items:flex-start; margin-bottom:32px;">
<div style="width:487px;">
<img src="../../images/basic_arithmetics.png" alt="Basic arithmetics" width="487">
</div>
<div style="flex:1; min-width:0; max-width:600px;" markdown="1">

Because summers not only sum, but also invert the signal, two summers are needed for addition (Upper left). Performing subtraction is then just a change of a cable in this patch (Upper right). For Multiplication there is a separate module, which also divides the result by 10 to prevent clipping (Lower left). Division can be done with a multiplier in the feedback path of an integrator, but it is imprecise. (Lower right)

</div>
</div>

### Patch 04 Op amp based modules

<div style="display:flex; gap:16px; align-items:flex-start; margin-bottom:32px;">
<div style="width:361px;">
<img src="../../images/op_amps.png" alt="Op amp" width="361">
</div>
<div style="flex:1; min-width:0; max-width:600px;" markdown="1">

As several other modules are mainly prepatched operational amplifiers, the operational amplifier module allows to understand some of the internals of analog computers.

An operational amplifier with just an input into the positive and negative inputs will always saturate. If it saturates to the negative or positive is decided by comparing the inputs, so it is a comparator (left image, first row). The comparator module is clamped and switches between -10/10V instead of the -15/15V of the op amp module.

If the output of an operational amplifier is fed back to its negative input with a resistor in the feedback path all other inputs on the negative input will be summed (and inverted) (left image, second row). The meter shows that the summer module does exactly the same thing as the op amp module in summer patching.

A capacitor in the feedback path of an operational amplifier makes it an integrator (Left image, third row). The integrator module and patched up op amp module implement this differently, as can be seen. I modelled capacitor leakage (default: on) and amplifier drift (default: off), which can be switched in the context menu.

An operational amplifier patched up as summer but uses both positive and negative inputs will amplify the difference between the two inputs. (Right image, upper row). For the patch I made signal A a saw and signal B the same saw + a pulse. Subtracting both signals should return the pulse. As can be seen the op amp patching can't replace the prebuilt differential amplifier module. For the second patch (right image, lower row) I subtract the integration with a patched up op amp module from the integration with the integrator module to look at the difference. 

</div>
<div>
<img src="../../images/diff_amp.png" alt="Diff amp" width="482">
</div>
</div>

## Synth patches

Here are some patches that build typical analog synth functions from the analog computer modules. The VCV patches are in the patches folder of this repository.

### Patch 05 An integrator is a kind of low-pass filter

<div style="display:flex; gap:16px; align-items:flex-start; margin-bottom:32px;">
<div style="width:374px;">
<img src="../../images/integrator_low_pass.png" alt="Integrator low pass" width="374">
</div>
<div style="flex:1; min-width:0; max-width:600px;" markdown="1">

(But a low-pass filter is not necessarily an integrator.)

</div>
</div>

### Patch 06a The solution of the differential equation f''(x) = -k × f(x) is a sinusoid

<div style="display:flex; gap:16px; align-items:flex-start; margin-bottom:32px;">
<div style="width:290px;">
<img src="../../images/sine_as_solution.png" alt="Sine as solution" width="290">
</div>
<div style="flex:1; min-width:0; max-width:600px;" markdown="1">

This is my favourite example of how this works. The equation f''(x) = -k × f(x) looks for a function whose second derivative is equal to the negative of the function itself. This is the sine. Suppose we have f''(x); how do we get to the right-hand side of the equation? Integrating f''(x) gives -f'(x). After inverting it with a summer, another integration gives -f(x). Thus we have derived -f(x) from f''(x). The k is inherently present through the scaling done by the input resistors, so we have -k × f(x). This should be equal to f''(x); therefore we can feed the output of the calculation back into the input, as it is equal anyway. The circuit then finds the solution by stabilizing to the given conditions.

In the patch, the lower row performs the actual calculation. Poti D is set to a small voltage to initialize the calculation, which is triggered with the push button next to the pot. Poti E models k explicitly and acts as a frequency control. Poti A just adds a fixed voltage that compensates for the capacitor leakage of the integrators (this models the solution to a modelled analog problem - you could also disable the leakage modelling on the integrators).

This is a filter circuit brought into self-resonance. Turn down the resonance and use it as a low-pass or band-pass filter. From here on I really like the sounds, although I am not sure whether the quirkiness comes from the analog modelling or the bad programming... but there is a quirkiness that reminds me of patching analog modules.

</div>
</div>

### Patch 06b The same patch also works as a state variable filter with low-pass and band-pass outputs

### Patch 06c Sweeping the cutoff with a triangle LFO (from patch 02b)

### Patch 07a Ring modulation with two sines

<div style="display:flex; gap:16px; align-items:flex-start; margin-bottom:32px;">
<div style="width:544px;">
<img src="../../images/ringmod.png" alt="Ring modulation" width="544">
</div>
<div style="flex:1; min-width:0; max-width:600px;" markdown="1">

With sines available, try ring modulation with the multiplier module. For a short metallic tone, raise the capacitor value on one integrator.

</div>
</div>

### Patch 07b Ring modulation with a sine and a saw

### Patch 07c Ring modulation with sine and saw combined with a band-pass filter (as in 06c)

### Patch 08 Envelopes

<div style="display:flex; gap:16px; align-items:flex-start; margin-bottom:32px;">
<div style="width:434px;">
<img src="../../images/envelopes.png" alt="Envelopes" width="434">
</div>
<div style="flex:1; min-width:0; max-width:600px;" markdown="1">

Here I try to build envelopes by putting the integrator into saturation, offsetting it so that it is 0 at saturation, and then, every time the integrator is fed a voltage, it ramps. Possibly not the best solution.

</div>
</div>

### Patch 09 LFO

<div style="display:flex; gap:16px; align-items:flex-start; margin-bottom:32px;">
<div style="width:289px;">
<img src="../../images/lfo.png" alt="LFO" width="289">
</div>
<div style="flex:1; min-width:0; max-width:600px;" markdown="1">

A triangle (and pulse) LFO can be built from an integrator (or op amp) combined with a comparator. This should also be the core of modules such as the Dual Slope Generator by Serge.

</div>
</div>

### Patch 10 Clock divider

<div style="display:flex; gap:16px; align-items:flex-start; margin-bottom:32px;">
<div style="width:139px;">
<img src="../../images/clock_divider.png" alt="Clock divider" width="139">
</div>
<div style="flex:1; min-width:0; max-width:600px;" markdown="1">

The clock is normalled to the A/D (analog-to-digital) module. For an incoming voltage, the module counts upwards in binary until it reaches the binary representation of the incoming voltage. The outputs of the bits therefore work as a kind of clock divider. In the patch I control four envelopes for four sawtooth waves. When the counting is finished, just change the input voltage to hear more counting.

</div>
</div>

### Patch 11 Stepped voltages

<div style="display:flex; gap:16px; align-items:flex-start; margin-bottom:32px;">
<div style="width:208px;">
<img src="../../images/stepped_voltages.png" alt="Stepped voltages" width="208">
</div>
<div style="flex:1; min-width:0; max-width:600px;" markdown="1">

Feeding the output of the A/D module into the D/A module creates a stepped wave - kind of a quantizer or sample-and-hold? This patch has an LFO going into the A/D module; the binary outputs are then patched back into the D/A module (experiment with patching it "wrong"). One output of the A/D is used to ping the filter, and the output of the D/A is used to control the frequency. Because the LFO and the clock are not in phase, the patterns change.

</div>
</div>

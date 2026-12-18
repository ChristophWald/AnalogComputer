## Synth patches

Here are some patches that build regular analog synth functions from the analog computer modules.

### Patch 05 A integrator is a kind of Low Pass Filter.
image link: integrator low pass

(But a Low Pass Filter is not necessarily an Integrator.)


### Patch 06a The solution of of the differential equation f(x)'' = - k <times> f(x) is a sinusoid.
image link: sine as solutions

This is my favourite example of how this works. The equation x'' = kx is looking for a function, which second derivative is equal to the negative of the function itself. This is the sine. Suppose we have f(x)'', how do we get to the right hand side of the equation? Integrating f(x)'' gives -f(x)'. After inverting it with a summer, another integration gives f(x). Thus we have derived -f(x) from f(x)''. The k is inherently there by the scaling done by the input resistors. So we have -k <times> f(x) and this should be equal to f(x)'', therefore we can put the output of the calculation into the input, as it is equal anyway. Then the circuit finds the solution by stabilizing to the given conditions.

In the patch the lower row gives the actual calculation. Poti D is set to a small voltage to initialize the calculation, which will be triggered with the push button next to the pot. Poti E models the k explicitly and is a frequency control. Poti A just adds a fixed voltage that compensates for the capacitor leakage of the integrators (this models the solution to a modelled analog problem - you could also disable for the leakage modelling on the integrators).

This is a filter circuit brought into self resonance. Turn down the resonance and use it as lowpass or bandpass filter.  From here on, I really like the sounds, although I am not sure, if the quirkyness comes from the analogue modelling or the bad programming... but there is quirkyness that reminds me of patching analog modules.

### Patch 06b The same patch is also a state variable filter with lowpass and bandpass output.

### Patch 06c Added a triangle LFO (from patch 02b) to sweep through the cutoff

### Patch 07a Ring modulation with two sines.

With sines available, try out ring modulation with the multiplier module. For a short metallic tone, raise the capacitor value on one integrator.

### Patch 07b Ring modulation with a sine and a saw

### Patch 07c Ring modulation with sine and saw combined with bandpass (as in 06c)




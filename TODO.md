# Rivet/286 to-do list

Rivet grew out of PMTEST, a DOS hosted operating system for testing the IA-16 compiler suite.

## Extender

- [x] Load PM16 code banks into extended memory.
- [x] Let applications allocate more than 512 KiB on machines with 12 to 16 MiB of RAM.
- [ ] Detect the 80287 at startup and use it when present. Use software floating point on machines without one.
- [ ] Save and restore the 80287 registers across DOS calls.
- [ ] Keep the DOS clock running during long calculations.
- [ ] Show C variables in the debugger and support stepping through far calls.

## Applications and tools

- [ ] Bind Rivet and a PM16 application into a single DOS executable.
- [ ] Add a C example that builds with the IA-16 SDK and runs under DOS.
- [ ] Run ScottFree on Rivet.
- [x] Run Berkeley SPICE3f5 with software floating point.
- [ ] Run Berkeley SPICE3f5 with the 80287.
- [ ] Develop a SPICE test suite for Rivet.
- [ ] Build the Rivet kernel with IA-16 Clang and LLD.

## Tests

- [ ] Run the demo automatically on emulated 286 and 386 machines.
- [ ] Port PMTEST's loader, heap and DOS service tests for all five memory models.
- [ ] Run PMTEST's protection and task switching tests under Rivet in 86Box and PCjs.

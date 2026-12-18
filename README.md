# Rivet/286

Rivet/286 is a DOS extender for the Intel 80286. It lets a 16-bit program
run code and read and write data directly in extended memory. DOS still
handles files and runs other programs. Rivet also runs on a 386.

Rivet grew out of PMTEST, a DOS hosted operating system for testing the
IA-16 compiler suite. [Running SPICE](#running-spice) · [To-do list](TODO.md)

## Run the demo in DOS

The GitHub download contains source only. A build puts the extender
(`RIVET.COM`) and the demo (`DEMO.P16`) in `build/`. Copy those two
files into a writable directory on your DOS drive.
[Build from source](#build-from-source)

Boot DOS with `HIMEM.SYS` loaded and `EMM386` disabled. MS-DOS 6.22 in
DOSBox-X works with a 286 or 386 CPU and 4 MiB of RAM. At the DOS prompt,
change to the directory containing the two files.

```text
RIVET DEMO.P16
TYPE RIVET.TXT
```

The demo creates or overwrites `RIVET.TXT`. The `TYPE` command prints
`Hello from Rivet/286.` [Demo source](examples/demo.asm) · [PM16 programming guide](docs/pm16.md)

## Build from source

To assemble the demo by itself, run NASM on your host.

```sh
nasm -f bin examples/demo.asm -o DEMO.P16
```

Building `RIVET.COM` takes GNU Make, NASM, DOSBox-X and a separate tool
called `legacycc`. Its `msc600` profile runs Microsoft C 6.00A and LINK.
You need to supply `legacycc` and the Microsoft tools.

With `legacycc` in a directory beside the Rivet checkout, build both files
from the Rivet directory.

```sh
make all demo
```

For another location, use `make LEGACYCC_HOME=/path/to/legacycc all demo`.
Set `LEGACYCC_DOSBOX` to the DOSBox-X executable if it is outside your
`PATH`. On macOS you can also open `Rivet286.xcodeproj` and press
Command-B. The Xcode project runs the same Makefile.

## How a 286 addresses memory

Suppose a program needs a 200 KiB table. Under real mode DOS, the program
shares 640 KiB of conventional memory with DOS and its drivers. It can
keep the table in extended memory and ask HIMEM to copy parts of it into
conventional memory. With expanded memory (EMS), it can map pages of the
table into a window.

In protected mode the 286 can work on the table where it sits. What
changes is how the processor finds the start of a segment.

- In real mode, the CPU multiplies the segment register by 16 and adds
  the offset. With the A20 address line enabled, the highest address is
  just under 64 KiB past the first megabyte.
- In protected mode, the segment register holds a **selector**. It picks
  an entry in a table that Rivet sets up. Each entry, called a
  **descriptor**, gives the segment's size, access rights and starting
  address. That address can be anywhere in the 286's 16 MiB address space.

The offset is still 16 bits wide, so each segment covers up to 64 KiB.
Four segments cover the 200 KiB table. A C compiler using the huge
memory model switches segments as the program indexes the array.
Rivet runs one application at a time, at the same privilege level as the
extender. [Intel 80286 Programmer's Reference Manual, figure 6-6][intel286]

## Heap memory

At startup Rivet asks HIMEM for its largest free block. The 286 can use
the part below 16 MiB. For PM16 version `0400h`, Rivet reserves 64 KiB
per code bank at the start of the block. The rest goes to the heap.
Earlier versions leave the whole block available to the heap. Rivet holds
the block until the program exits, including while it runs a DOS child.
The extender itself occupies 64 KiB of conventional memory.

Rivet supports up to 112 allocations. With just the first 64 KiB of
extended memory in use, a huge model program has nearly 11 MiB of heap
on a 12 MiB PC and nearly 15 MiB on a 16 MiB PC. It can take the whole
heap in one allocation. On the 16 MiB machine, a C program can call
`malloc(12UL * 1024 * 1024)` and index the result as a single array.
Link it with an IA-16 C library that uses version 3 of Rivet's heap
service. Older huge model libraries can allocate 512 KiB at a time.
Small and medium model C programs use the near heap for `malloc`. In the
compact and large models the IA-16 library limits each allocation to
32,767 bytes. [PM16 heap requests](docs/pm16.md#heap-requests)

## Executable size

Each code segment, also called a bank, holds up to 65,280 bytes. A program
with 1 MiB of code needs at least 17 banks. [PM16 version 0400h](docs/pm16.md#code-in-extended-memory)
supports up to 32 banks in extended memory. Earlier versions load code
in conventional memory. Static data and the stack always use conventional
memory.

| PM16 model and version | Code banks | Maximum code (bytes) | Maximum file (bytes) | Conventional RAM for the program |
| --- | ---: | ---: | ---: | ---: |
| Small, 0100h (demo) | 1 | 65,280 | 130,078 | 128 KiB |
| Medium, 0200h | 2 | 130,560 | 195,406 | 192 KiB |
| Compact, 0200h | 1 | 65,280 | 260,976 | 320 KiB |
| Compact, 0201h or large, 0200h | 2 | 130,560 | 326,272 | 384 KiB |
| Huge, 0300h | 2 | 130,560 | 392,344 | 448 KiB |
| Huge, 0301h | 3 | 195,840 | 457,648 | 512 KiB |
| Medium, 0400h | 2–32 | 2,088,960 | 2,154,550 | 64 KiB |
| Large, 0400h | 2–32 | 2,088,960 | 2,285,440 | 256 KiB |

The file contains a header, code and initialized data. The loader supplies
space for the stack and uninitialized data. Small and medium programs
share one segment between data and stack. The other models have a
separate stack.

## Calling DOS

A PM16 program calls Rivet through interrupt 60h. To write a file, Rivet
copies up to 512 bytes at a time into a buffer DOS can address. On a 286,
returning to real mode to call DOS takes a CPU reset. Rivet gives the
PC/AT BIOS a return address before the reset. The program stays in RAM
and resumes in protected mode after the write.

Programs can search directories, keep eight files open and use DOS
standard input and output for redirection. To pass a command line and
environment, start the program with `RIVET /R APP.P16 arguments`. It
can also run a DOS `.COM` or `.EXE` and read the child's exit status.

## DOS extenders on the 286 and 386

| Environment | Program memory | Services |
| --- | --- | --- |
| [Real mode DOS][msdos] | A `.COM` starts in one 64 KiB segment. An MZ `.EXE` can use several segments in conventional memory. Programs can load overlays from disk. | DOS and BIOS interrupts |
| [Rational DOS/16M][dos16m] (286) | Both code and data can occupy segments in extended memory. | DOS calls, direct hardware access and a protected mode debugger |
| Rivet/286 | Code and the heap can use extended memory. Static data and the stack use conventional memory. | File and process services through interrupt 60h |
| [Watcom DOS/4GW][watcom] (386) | A 32-bit Linear Executable (LE) uses a flat address space. | DOS and BIOS calls, interrupt handling, DOS Protected Mode Interface (DPMI) services and optional virtual memory |

The 386 added 32-bit registers and offsets. An extender such as DOS/4GW
can give a program a flat address space, so a single segment covers the
entire 200 KiB table. The processor can address 4 GiB this way. Paging
lets an operating system map that space to RAM in 4 KiB pieces. Virtual
8086 mode lets it run real mode programs under a protected mode
supervisor. The 386 can also switch back to real mode without a reset.
Rivet uses the 286 instructions and the PC/AT reset on both processors.
[Intel 386 memory addressing][intel386] · [Virtual 8086 mode][v86]

## Running SPICE

The 286 port of [Berkeley SPICE3f5][spice] runs in batch mode with
software floating point. The size-optimized build has 401,684 bytes of
code in seven banks. Rivet loads them into 448 KiB of extended memory.
The program uses one 64 KiB segment for its data and stack.

You need the medium model PM16 `0400h` build of `SPICE.P16`, supplied
separately. Copy it, `RIVET.COM` and the [example circuits](examples/spice/)
to a writable DOS directory. Boot DOS with `HIMEM.SYS` loaded and
`EMM386` disabled. From that directory, run

```text
RIVET /R SPICE.P16 -r DIVIDER.RAW DIVIDER.CIR
TYPE DIVIDER.RAW
```

The two 1 kΩ resistors divide a 10 V supply in half. Under `Values:`
you should see 10 V at `in`, 5 V at `out` and −0.005 A at `v1#branch`.
The other examples calculate how a capacitor charges over time and how
the voltage across a diode changes as the supply rises.

```text
RIVET /R SPICE.P16 -r RC.RAW RC.CIR
RIVET /R SPICE.P16 -r DIODE.RAW DIODE.CIR
```

## The 80287 math coprocessor

The 80287 stays in protected mode when the 286 resets to call DOS. Rivet
needs to save the program's floating point registers, put the coprocessor
in real mode for DOS, then restore the registers and resume the program.

PMTEST's small model C library uses the 80287 for single precision
addition, subtraction, multiplication and division when the chip is
present. Rivet applications currently use software floating point.

## What would it take to run Doom?

The original DOS version of Doom needs a 386 or later, 4 MiB of RAM and
VGA. A 286 port would need a renderer that can do Doom's 32-bit fixed
point arithmetic with 16-bit instructions. Doom8088 speeds up its renderer
by drawing floors and ceilings without textures. [Doom system
requirements][doom] · [Doom8088][doom8088]

A 320 × 200 frame at one byte per pixel fits in a single 286 segment.
Maps and textures could occupy other segments in the heap. Rivet provides
file access. The port would also need VGA output, keyboard input and a
timer. Digitized sound would need sound card interrupts and DMA buffers.
[id Software's renderer notes][renderer]

## Source layout

| Directory | Contents |
| --- | --- |
| `examples/` | Assembly demo and SPICE circuits |
| `src/pcat/` | Program loader, protected mode entry and return to DOS |
| `src/abi/` | DOS service request records |
| `src/heap/`, `src/xms/` | Heap allocator and XMS driver interface |
| `src/startup/`, `src/path/` | Application startup, DOS paths and child processes |

## Source style

Format C sources and headers with the LLVM style in `.clang-format`.
Keep shared code compatible with Microsoft C 6.00A. The kernel and path
extension each compile several C files as one translation unit. Keep
their implementation includes in order. Use segmented pointer qualifiers
in platform code and at the application interface.

In NASM files, put labels at the left margin, indent instructions four
spaces and put a space after each operand comma.

## License

Rivet/286 uses the [ISC license](LICENSE).

[intel286]: https://bitsavers.trailing-edge.com/components/intel/80286/210498-005_80286_and_80287_Programmers_Reference_Manual_1987.pdf
[intel386]: https://pdos.csail.mit.edu/6.828/2009/readings/i386/s05_03.htm
[v86]: https://pdos.csail.mit.edu/6.828/2009/readings/i386/s15_02.htm
[msdos]: https://www.pcjs.org/documents/books/mspl13/msdos/encyclopedia/section2/
[dos16m]: https://kguttag.com/wp-content/uploads/2023/07/1990-340-Family-THIRD-PARTY-GUIDE-4th-edition.pdf
[watcom]: https://open-watcom.github.io/open-watcom-1.9/pguide.html
[spice]: https://ptolemy.berkeley.edu/projects/embedded/pubs/downloads/spice/spice.html
[doom]: https://classicdoom.com/doominfo.htm
[doom8088]: https://github.com/FrenkelS/Doom8088
[renderer]: https://github.com/id-Software/DOOM/blob/master/linuxdoom-1.10/README.asm

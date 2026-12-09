# Microprocessor Virtual Machine & Disassembler (`vmx`)

[![Build & Test](https://github.com/mariano-andres-horianski/virtual-machine-asm/actions/workflows/ci.yml/badge.svg)](https://github.com/mariano-andres-horianski/virtual-machine-asm/actions/workflows/ci.yml)

A C11 virtual machine and disassembler implementing the custom microprocessor instruction set architecture (MV1 & MV2) specified for the **Computer Architecture** course at Universidad Nacional de Mar del Plata (UNMdP). It loads compiled `.vmx` binaries and `.vmi` memory-image snapshots, translates segmented logical addresses with bounds checking, executes a 32-opcode instruction set with hardware-style stack/subroutine support, and disassembles machine code back into readable assembly.

---

## Architecture

```mermaid
flowchart TD
    A[".vmx / .vmi Binary"] --> B["Header Loader & Version Detector (maquina.c)"]
    B --> C["Segmented RAM (16 KB) & 8-Entry Segment Table"]
    B --> D["32-Register CPU State (IP, SP, BP, LAR/MAR/MBR, CC, CS..PS)"]
    C --> E["Fetch / Decode Loop (leerInstrucciones)"]
    D --> E
    E --> F["32-Entry Function-Pointer Opcode Table (instrucciones.c)"]
    F --> G["SYS I/O & .vmi Breakpoint Debugger"]
    C --> H["Disassembler v1 / v2 (-d flag)"]
```

### Memory Model & ISA Summary

- **Segmented Memory:** Default `16 KB` RAM (configurable via `m=M` in KB) backed by an 8-entry segment descriptor table (`base`, `size`). Every logical access (`[segment_index << 16 | offset]`) is translated to a physical address via `calcDirFisica()`, halting with a segmentation fault on out-of-bounds offsets or invalid segment indices.
  - **MV1:** `CS` (Code), `DS` (Data).
  - **MV2:** Up to 6 segments — `PS` (CLI Parameters), `KS` (String Constants), `CS` (Code), `DS` (Data), `ES` (Extra), `SS` (Stack).
- **CPU Registers:** 32 × 32-bit registers including memory-interface registers (`LAR`, `MAR`, `MBR`), control (`IP`, `OPC`, `OP1`, `OP2`, `SP`, `BP`), general-purpose (`EAX`–`EFX`, supporting 32-bit `E*X`, 16-bit `*X`, high-byte `*H`, and low-byte `*L` sub-register access in MV2), `AC` (division remainder / accumulator), `CC` (Negative `N` and Zero `Z` flags), and segment registers (`CS`, `DS`, `ES`, `SS`, `KS`, `PS`).
- **Instruction Set (32 Opcodes):**
  - **Data & Arithmetic:** `MOV`, `ADD`, `SUB`, `MUL`, `DIV`, `CMP`, `SWAP`, `LDL`, `LDH`, `RND`
  - **Bitwise & Shifts:** `AND`, `OR`, `XOR`, `NOT`, `SHL`, `SHR`, `SAR`
  - **Control Flow & Stack:** `JMP`, `JZ`, `JP`, `JN`, `JNZ`, `JNP`, `JNN`, `PUSH`, `POP`, `CALL`, `RET`, `STOP`
  - **System Calls (`SYS`):** `0x1` formatted input, `0x2` formatted output (binary/hex/octal/char/decimal bitmask), `0x3` string read, `0x4` string write, `0x7` clear screen, `0xF` breakpoint + `.vmi` image dump (interactive step/continue/quit).

---

## Quick Start

Requires a C11 compiler (`gcc`) and `make`.

```bash
# Build the VM executable (strict C11: -Wall -Wextra -Werror -fno-common -O2)
make

# Run the included MV1 example (computes 1+2+3+4+5 = 15) and print disassembly
./vmx examples/sum_demo.vmx -d

# Run the C unit & integration test suite
make test

# Remove build artifacts
make clean
```

> **Note on executable name:** Per the UNMdP course specification, the CLI expects the binary name to contain `vmx` (built automatically as `vmx` on Linux/macOS and `vmx.exe` on Windows via `make`).

### CLI Usage

```text
vmx [file.vmx | file.vmi] [file.vmi] [m=M] [-d] [-p param1 param2 ...]
```

| Flag / Arg | Description |
|---|---|
| `file.vmx` | Compiled VMX program (v1 or v2) to load and execute |
| `file.vmi` | Virtual machine image file (load snapshot, or target file for `SYS 0xF` breakpoints) |
| `m=M` | Override RAM size to `M` KB (default: `16` KB) |
| `-d` | Print disassembled instructions (and `KS` constants in v2) |
| `-p ...` | Populate the MV2 Param Segment (`PS`) and push `argc`/`argv` onto the guest stack |

### Sample Output (`./vmx examples/sum_demo.vmx -d`)

Source assembly is in [`examples/sum_demo.asm`](examples/sum_demo.asm) (hand-encoded into [`examples/sum_demo.vmx`](examples/sum_demo.vmx) directly from the ISA binary specification, since the course's `.vmt` assembler is closed-source):

```text
Archivo abierto correctamente
Encabezado leido correctamente
Inicio de ejecucion del programa examples/sum_demo.vmx (version 1)
[002E]: 15

Fin de ejecucion del programa
[0000] 90 00 00 0A                  |  MOV    EAX    0
[0004] 90 00 05 0B                  |  MOV    EBX    5
[0008] 51 0B 0A                      |  ADD    EAX    EBX
[000B] 92 00 01 0B                  |  SUB    EBX    1
[000F] 95 00 00 0B                  |  CMP    EBX    0
[0013] 85 00 08                      |  JNZ    8
[0016] 70 0A 1B 00 00              |  MOV    [DS + 0]    EAX
[001B] 50 1B 0D                      |  MOV    EDX    DS
[001E] 9E 00 04 0C                  |  LDH    ECX    4
[0022] 9D 00 01 0C                  |  LDL    ECX    1
[0026] 90 00 01 0A                  |  MOV    EAX    1
[002A] 80 00 02                      |  SYS    2
[002D] 0F                              |  STOP
```

---

## Project Structure

```text
virtual-machine-asm/
├── main.c                  # CLI parsing, memory allocation, Param Segment setup, entry point
├── maquina.h               # CPU constants, register enum, segment descriptor struct, prototypes
├── maquina.c               # .vmx/.vmi loader, address translation, fetch/decode loop, stack init
├── instrucciones.c         # All 32 instruction & SYS handlers (arithmetic, jumps, stack, I/O)
├── disassembler.c          # MV1 machine-code disassembler
├── disassemblerMV2.c       # MV2 disassembler (Const Segment strings, sub-registers, size prefixes)
├── examples/
│   ├── sum_demo.asm        # Readable assembly source for the sample loop program
│   └── sum_demo.vmx        # Compiled 54-byte MV1 binary fixture
├── tests/
│   └── test_vm.c           # C11 assert-based tests (bounds, MV1 loop, DIV/0, MV2 CALL/RET, loader)
├── Makefile                # Cross-platform build & test targets
└── .github/workflows/ci.yml
```

---

## Key Design Decisions & Debugging Notes

- **Function-Pointer Dispatch Table (`instrucciones[32]`):** Decoded 5-bit opcodes index directly into an array of handler pointers (`O(1)` dispatch) instead of a large `switch` block, with unused opcodes (`0x09`, `0x0A`) mapped to `NO_ACCESIBLE`.
- **Big-Endian Memory & Binary Parsing:** All multi-byte operands, headers, and stack frames use explicit byte shifting so the binary format behaves consistently regardless of host endianness.
- **Hard-Won Low-Level Fixes:** Key bugs resolved during development and post-course hardening include jump `IP` segment-base offsets, validating `numSegmento < ENT` before indexing the segment descriptor table, shifting `registros[CS] >> 16` in the MV2 breakpoint loop, fixing `extern` global linkage for modern GCC `-fno-common`, fixing the MV1 16-bit header size shift, and seeding `srand()` once at startup rather than inside `RND`.

---

## My Role (3-Person Team)

Built collaboratively for UNMdP Computer Architecture (3-person team, **100+ commits** authored by me):
- Implemented the majority of the instruction execution handlers (`instrucciones.c`) and the `.vmx` binary header/segment loader (`maquina.c`).
- Debugged runtime faults across jump `IP` handling, segmentation-fault bounds checks, sub-segment assignment, `SYS` I/O, and MV2 disassembly.
- Added post-course C11 portability fixes (`-Wall -Wextra -Werror -fno-common`), the cross-platform `Makefile`, sample `.vmx` fixture, C test suite, and GitHub Actions CI.

# TRM and official reference index

Use this file as the **single official-document entry point** for the training framework.

This repository is stage-based.
Do **not** begin from random source files or scattered notes.

Instead, do this:

1. identify the active stage
2. use this file to choose the correct official manual
3. only then drop to code, DTS, registers, or logs

---

## Official web entry points

### 1. SoC-level reference
**JH7110 Technical Reference Manual**
Official web entry:
- https://doc-en.rvspace.org/JH7110/TRM/

Use this first for:
- boot process at SoC level
- system memory map
- clock and reset
- GPIO
- system control registers
- power management
- interrupt architecture

This is the primary reference for:
- SPL first light
- DDR probe
- low-level address reasoning
- clock/reset dependency tracing

---

### 2. Boot-chain reference
**JH-7110 Boot User Guide (VisionFive 2)**
Official web entry:
- https://doc-en.rvspace.org/VisionFive2/Boot_UG/

Use this first for:
- BootROM role
- SPL role
- OpenSBI role
- U-Boot role
- boot flow
- boot process memory map
- boot mode settings
- boot-source responsibility boundaries

This is the primary reference for:
- SBI handoff
- U-Boot early
- “who loads whom” questions
- boot-source reasoning

---

### 3. Software integration reference
**VisionFive 2 Single Board Computer Software Technical Reference Manual**
Official web entry:
- https://doc-en.rvspace.org/VisionFive2/SWTRM/index.html

Use this first for:
- compiling U-Boot
- compiling Linux
- compile and update Linux kernel
- replacing the DTB files to be loaded
- moving rootfs, kernel, and DTB into the board
- software-side deployment flow

This is the primary reference for:
- Linux first light
- DTB deployment
- kernel/rootfs staging
- boot partition preparation
- extlinux-oriented software integration questions

---

### 4. Board-level hardware reference
**VisionFive 2 Hardware / Datasheet**
Official web entry:
- https://doc-en.rvspace.org/VisionFive2/Datasheet/VisionFive_2/hardware.html

Use this first for:
- processor summary
- memory capacity
- storage facts
- board-level assumptions
- “does this board actually have X?” questions

This is the primary reference for:
- board-side resource assumptions
- storage/media assumptions
- memory-capacity assumptions
- board-level network/storage context

---

### 5. U-Boot board reference
**U-Boot VisionFive2 board page**
Official web entry:
- https://docs.u-boot.org/en/v2025.07/board/starfive/visionfive2.html

Use this first for:
- current board-level U-Boot baseline
- mainline support overview
- building U-Boot
- device-tree selection
- flashing
- boot source selection
- debug UART behavior

This is especially useful when:
- training needs a current reference baseline
- the active stage is U-Boot early
- the active issue is around board-specific U-Boot expectations

---

## Stage-to-manual lookup rule

### Stage 1: SPL first light
Read in this order:
1. JH7110 TRM
2. JH-7110 Boot User Guide

Use this stage to answer:
- did execution enter SPL?
- are we still before DDR?
- do clock/reset/QSPI/UART assumptions make sense?

---

### Stage 2: DDR probe
Read in this order:
1. JH7110 TRM
2. JH-7110 Boot User Guide

Use this stage to answer:
- did DDR init complete?
- are selected DDR test addresses stable?
- is the failure still a DDR boundary or already a later-stage boundary?

---

### Stage 3: SBI handoff
Read in this order:
1. JH-7110 Boot User Guide
2. JH7110 TRM

Use this stage to answer:
- did SBI firmware execute?
- is the handoff from M-mode to the next stage correct?
- are entry address and payload / DTB assumptions consistent?

---

### Stage 4: U-Boot early
Read in this order:
1. JH-7110 Boot User Guide
2. JH7110 TRM
3. U-Boot VisionFive2 board page

Use this stage to answer:
- are we before relocation or after relocation?
- is the prompt boundary reachable?
- are clock/reset/device-tree assumptions blocking U-Boot early?

---

### Stage 5: U-Boot network
Read in this order:
1. VisionFive 2 Hardware / Datasheet
2. JH7110 TRM
3. U-Boot VisionFive2 board page

Use this stage to answer:
- does the board-side network assumption make sense?
- are MAC/PHY/MDIO dependencies plausible?
- is the failure on board side or server / environment side?

---

### Stage 6: Linux first light
Read in this order:
1. VisionFive 2 Software TRM
2. VisionFive 2 Hardware / Datasheet
3. JH-7110 Boot User Guide

Use this stage to answer:
- is the Image / DTB / bootargs pairing correct?
- is deployment to the boot medium correct?
- is the boundary before kernel visibility or after earliest kernel visibility?

---

## Practical usage rules

### Rule 1
Always speak in **stage language first**:
- SPL first light
- DDR probe
- SBI handoff
- U-Boot early
- U-Boot network
- Linux first light

Do not begin with raw register discussion unless the stage has already been identified.

### Rule 2
Use **one official source first**, not five at once.

If the active stage is clear, start from the manual listed above for that stage.

### Rule 3
Use board docs for **board facts**, not for SoC-internal reasoning.

### Rule 4
Use the SoC TRM for **address-level reasoning**, not for high-level deployment flow.

### Rule 5
If the failure boundary is still unclear, go back to:
- `docs/stages/<current-stage>.md`
- `out/stages/<current-stage>/stage-context.md`

Only then choose the manual.

---

## Relationship to the rest of this repo

Use this file together with:

- `docs/stages/*.md`
  - stage intent, success criteria, escalation boundaries
- `docs/references/jh7110-memory-map.md`
  - quick address-level cheat sheet
- `docs/references/jtag-openocd.md`
  - stage-oriented JTAG/OpenOCD usage
- `docs/references/flash-layout.md`
  - staging and image-placement reasoning
- `docs/references/visionfive2-source-map.md`
  - real reference baseline behind current helpers
- `docs/templates/bringup-log.md`
  - experiment recording

---

## Important note

This repository uses training names at the workflow layer:

- Training SoC: `starsix`
- Training Board: `visionsix2`
- Training Profile: `visionsix2-bringup`

But official documentation still describes the current reference baseline using the real names and the real board documentation stack.
That is expected.
Starsix staged production delivery
=================================

Stages are cumulative commits. Independence means that a commit owns only
its stage's production changes and explicitly depends on earlier commits.
It does not mean that hardware dependencies can be removed.

S1: minimal boot baseline
------------------------
UART0, SMP and GPIO restart require the existing SYS clock, PLL, reset and
System pinctrl providers. These are baseline prerequisites, not promises
that every future consumer has passed. No AON consumer, extra UART, cache,
I2C, PMIC, network, RTC or MMC device is introduced in this stage.

The production entry is visionsix2_min_defconfig and the v1.3b board DTB.
Test consumers, observer instrumentation and debug configurations belong
to a separate validation branch. Reorganized commits start with board
validation pending; old Tested-on evidence is retained only as reference.

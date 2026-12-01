CANbuddy
########

Zephyr firmware for a Seeed XIAO RP2040 with an MCP2515 CAN controller.
It listens to the robot's CAN bus (roboRIO heartbeat and team frames)
and drives a WS2812 LED strip that shows robot state.

Requirements
************

* nRF Connect SDK **v3.4.2** and its matching toolchain.
  The ``hal_rpi_pico`` submodule is pinned to the revision this SDK's
  Zephyr expects, so other SDK versions won't build without updating it.
* Submodules: ``git submodule update --init`` (``hal_rpi_pico``, ``pixlib``).
  Their nested submodules aren't needed.

Building
********

.. code-block:: console

   west build -p always -d bb -b xiao_rp2040/rp2040 . -- \
     -DMODULE_EXT_ROOT=. \
     "-DZEPHYR_EXTRA_MODULES=$PWD/hal_rpi_pico;$PWD/pixlib"

In the nRF Connect VS Code extension, use SDK v3.4.2 with the v3.4.2
toolchain and add the two ``-D`` options above as extra CMake arguments.

Flashing
********

Hold **BOOT** on the XIAO while plugging in USB; it mounts as ``RPI-RP2``.
Copy ``bb/CANbuddy/zephyr/zephyr.uf2`` to it, or run ``west flash -d bb``.

The shell and logs are on the board's USB serial port. ``pub`` fakes CAN
messages for bench testing (``pub r``/``pub b`` alliance, ``pub e`` toggle
enabled, ``pub m <elevator> <coral>`` manipulator).

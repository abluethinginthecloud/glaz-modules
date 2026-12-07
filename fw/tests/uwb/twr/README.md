# Portable UWB protocol tests

These tests compile the **same C source** used by the Glaz BIG UWB initiator and
responder. They do not use Zephyr or require a connected radio. Run from the
repository root using a host C11 compiler and CMake:

```sh
cmake -S fw/tests/uwb/twr -B build/twr-host
cmake --build build/twr-host
ctest --test-dir build/twr-host --output-on-failure
```

Alternatively, on a host with GCC:

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Wconversion -Wsign-conversion -pedantic \
  -fsanitize=undefined -I fw/examples/uwb-common \
  fw/examples/uwb-common/twr.c fw/tests/uwb/twr/test_twr.c -o /tmp/glaz_twr_test
/tmp/glaz_twr_test
```

Checks include a byte-for-byte reference REPORT vector, all four frame types,
truncated and oversized frames, unsupported signatures and versions, invalid
addresses, wrong PAN/role/exchange correlation, invalid timestamps, exact 40-bit encoding, independently wrapping
clocks with +/-30 ppm offsets, asymmetric turnarounds, negative or excessive
ranges, products exceeding 64-bit integer capacity, and fixed-size ten-sample arithmetic means (including rounding, interrupted batches, invalid inputs, the maximum valid range and one million consecutive samples). Floating-point results
are compared to the known synthetic propagation time, accounting for timestamp
quantization. These checks are not a radio simulation, NCS cross-build, hardware
calibration or MISRA compliance assessment.

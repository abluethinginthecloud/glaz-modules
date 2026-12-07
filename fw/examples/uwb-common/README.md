# Glaz BIG four-frame asymmetric double-sided two-way ranging

Both applications use one portable wire codec and one range calculation, and
one common radio configuration over the native DW3110 device API. They operate
as one initiator / one responder pair with no BLE, Wi-Fi, IP stack or bootloader.
The protocol is intentionally small and versioned, not FiRa or a standardized
interoperable ranging profile. Frames use a standard short-address MAC header
with a private application payload. No cryptographic authentication or STS is
implemented.

## Exchange and timestamp ownership

```text
Initiator (clock A)                         Responder (clock B)
      t1: POLL TX  ------------------------->  t2: POLL RX
      t4: RESPONSE RX <---------------------  t3: RESPONSE TX
      t5: FINAL TX ------------------------->  t6: FINAL RX
          REPORT RX <-----------------------  REPORT(t2,t3,t6)
      compute distance from t1..t6
```

Each timestamp is read from the DW3110 hardware. REPORT returns the responder's
three actual local values. The REPORT transmission timestamp is irrelevant to
ToF. There is no assumption about constant MCU response latency, no delayed-TX
schedule, and no fabricated timestamp. This avoids dependence on a predicted
TX time while reducing clock-skew sensitivity compared with ordinary
single-sided TWR. It uses the engineering lesson of returning actual TX times,
not private application source or the alternate DW3300Q register map.

With all subtractions evaluated modulo 2^40 on the appropriate device clock:

```text
Ra = (t4 - t1)      Da = (t5 - t4)     on clock A
Rb = (t6 - t3)      Db = (t3 - t2)     on clock B
ToF_DTU = (Ra*Rb - Da*Db) / (Ra + Rb + Da + Db)
distance_m = ToF_DTU * 299702547 / (499200000 * 128)
```

The asymmetric DS-TWR estimator cancels the leading error from relative clock
skew; absolute oscillator error, antenna delay, multipath, timestamp noise and
motion remain. Valid intervals must be positive and at most 100 ms; the native
40-bit clock wraps about every 17.2 s. Products are evaluated in binary64, not
64-bit integer arithmetic. Negative or above-200-m results are rejected, not
clamped or replaced with a previous distance. The 200 m bound is a software
plausibility limit rather than a radio range specification.

The 3 ms host turnaround gives the other role time to read its
timestamp and re-arm RX. The peer frame receive bound remains 80 ms, TX 30 ms,
and responder idle listen 500 ms. The initiator schedules exchanges at an
absolute 25 ms start-to-start period (target 40 Hz), not a 25 ms delay after
each completed exchange. If a deadline is missed, it records an overrun,
allows the peer to re-arm and resynchronizes the schedule without catch-up
bursts. Invalid or unrelated frames are discarded within the same receive
deadline. The initiator uses an incrementing 32-bit exchange ID from a random
start; the low byte is the MAC sequence number. This correlates exchanges
but does not authenticate peers.

The initiator accumulates exactly ten consecutive valid ranges in a fixed
32-bit sum and count (8 bytes). Each non-overlapping batch yields a simple
arithmetic mean rounded to the nearest millimetre, targeting four RTT results
per second. An unsuccessful exchange discards the incomplete batch. No stale
or invalid sample is included, and there is no median or outlier rejection
beyond the existing protocol and distance validity checks. The responder
reports every ten successful REPORT transmissions to reduce RTT traffic.
Actual 40 Hz operation and 4 Hz publication depend on completing the exchanges
within the 25 ms budget. Use the timing and overrun counters to assess the rate.

## Wire format (little endian, no FCS in software buffers)

| Offset | Bytes | Field |
| --- | ---: | --- |
| 0 | 2 | Frame control `0x8841`: data, PAN compression, short addresses |
| 2 | 1 | MAC sequence number = low byte of exchange ID |
| 3 | 2 | PAN ID (default `0xB1A2`) |
| 5 | 2 | Destination short address |
| 7 | 2 | Source short address |
| 9 | 2 | Signature `GU` |
| 11 | 1 | Protocol version `1` |
| 12 | 1 | POLL=1, RESPONSE=2, FINAL=3, REPORT=4 |
| 13 | 4 | Exchange ID |
| 17 | 5 | REPORT only: t2, POLL RX |
| 22 | 5 | REPORT only: t3, RESPONSE TX |
| 27 | 5 | REPORT only: t6, FINAL RX |

POLL, RESPONSE and FINAL have 17 bytes; REPORT has 32. The driver adds the
hardware two-byte FCS, validates it during RX, and removes it before decoding.
The decoder requires exact lengths, frame control, signature, version, legal
addresses and matching sequence byte. The radio helper additionally checks PAN,
role addresses, frame type and exchange ID. Default short addresses are
initiator `0x0001` and responder `0x0002`. Each pair must use the same PAN and
addresses in both application builds. For multiple independent pairs, allocate
different endpoint addresses; this is not a multi-anchor scheduler.

## PHY and calibration

Both roles use the same fixed reference profile: channel 5, 1024-symbol
preamble, PAC32, preamble code 9, DW 8-symbol SFD, 850 kbit/s, standard PHR,
SFD timeout 1001, STS off, PDoA mode 0. Reference TX RF settings are PG delay
`0x34` and TX power register `0xFDFDFDFD`. These register values are not dBm or
proof of regulatory compliance. Antenna delay seeds are TX=16385 and RX=16385
DTU, configurable separately for each board through application Kconfig.
Calibrate these initial values for the antenna configuration.

Start with a clear line of sight and known antenna-reference-plane separation,
record distributions (not one sample), then calibrate antenna delays for the
actual assemblies. Test at several distances and under the intended conditions;
metal, occlusion, mounting, temperature and antenna orientation affect accuracy.
Use a permitted RF test setup and validate spectral emissions and actual ranging
performance before deployment. This educational sample is not a safety-rated
positioning or collision-prevention implementation.

## Verification

[Portable host tests](../../tests/uwb/twr/README.md) exercise serialization and
mathematics and averaging. The DW3110 driver and two-way ranging workflow have
been tested on physical Glaz BIG hardware with NCS 3.3.0. The scheduler targets
40 acquisitions/s and four averaged results/s; use RTT timing counters to
measure the achieved rate. The example uses Doxygen for the ABTC C APIs; the separate
third-party HAL is unmodified. See the [driver](../../drivers/uwb/dw3110/README.md).

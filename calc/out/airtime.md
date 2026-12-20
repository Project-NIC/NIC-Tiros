# NIC-Tiros — the frames' time on air (`calc/airtime.py`)

Semtech SX1261/2 datasheet rev 1.2, 6.1.4: explicit header, CRC, CR 4/5, preamble 8.

| frame | bytes | SF7/250 | SF7/125 | SF9/125 | SF12/125 |
|---|---|---|---|---|---|
| beacon | 26 | 30.8 ms | 61.7 ms | 205.8 ms | 1646.6 ms |
| live | 22 | 28.3 ms | 56.6 ms | 205.8 ms | 1482.8 ms |
| live + GNSS | 37 | 41.1 ms | 82.2 ms | 267.3 ms | 1974.3 ms |
| command | 11 | 20.6 ms | 41.2 ms | 144.4 ms | 1155.1 ms |
| answer | 17 | 25.7 ms | 51.5 ms | 164.9 ms | 1318.9 ms |
| table piece (200 B) | 216 | 171.6 ms | 343.3 ms | 1086.5 ms | 7872.5 ms |
| SMP, an upload (180 B) | 216 | 171.6 ms | 343.3 ms | 1086.5 ms | 7872.5 ms |
| SMP, its answer | 29 | 33.4 ms | 66.8 ms | 226.3 ms | 1646.6 ms |

## The live view on channel B, SF7/250 — no limit

| rate | GNSS in | the channel busy |
|---|---|---|
| 5 Hz | never | 14 % |
| 5 Hz | every 10th | 15 % |
| 5 Hz | every frame | 21 % |
| 10 Hz | never | 28 % |
| 10 Hz | every 10th | 30 % |
| 10 Hz | every frame | 41 % |
| 20 Hz | never | 57 % |
| 20 Hz | every 10th | 59 % |
| 20 Hz | every frame | 82 % |
| 30 Hz | never | 85 % |
| 30 Hz | every 10th | 89 % |
| 30 Hz | every frame | 123 % |

## The live view on channel A, SF12/125 — 10 % within any hour

A frame no sooner than ten times its time on air, so the live view alone keeps the 10 %:

| frame | bytes | on air | the next no sooner than |
|---|---|---|---|
| live | 22 | 1483 ms | 14.8 s |
| live + GNSS | 37 | 1974 ms | 19.7 s |

A table of 546 B (the 41 settings of today, by default) is 3 pieces, 515 ms on channel B.
A beacon at SF12/125 every 60 s: 2.7 % of the time; every 5 s: 33 %.
A firmware of 226820 B (Hamilton's image) is 1261 requests, 4.3 min on air on channel B.

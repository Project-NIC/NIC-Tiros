# NIC-Tiros — the record's size (`calc/record.py`)

| the fast stream | blocks a second | kB/s | Baker's 128 MB | Able's 8 GB | Able's 32 GB |
|---|---|---|---|---|---|
| 1000 Hz | 59.8 | 30.6 | 1.2 h | 73 h | 291 h |
| 500 Hz | 30.2 | 15.5 | 2.3 h | 144 h | 575 h |
| 200 Hz | 12.5 | 6.4 | 5.6 h | 348 h | 1393 h |
| 100 Hz | 6.6 | 3.4 | 10.6 h | 662 h | 2650 h |

A rocket's flight with the default table — 3 s of the ring and 8 s up at 1000 Hz, 60 s down at 100
Hz: **0.5 MB**; Baker holds some 238 such flights.

The room a file takes, a sixteenth of the memory, at 1000 Hz: Baker's 8 MB some 4.4 min; Able's card
of 8 GB 500 MB, some 4.5 h; of 32 GB 2 GB, some 18.2 h.

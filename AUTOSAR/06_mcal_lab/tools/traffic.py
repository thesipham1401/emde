"""traffic.py - the SPI traffic of the Comms app: what the application reads over SPI, how often, and the budgets.

One table for the Requirements page (§4 SPI traffic), the checker's bus load estimate and the tests. app/Comms.h holds the same
values as C constants; a Python test checks that the two agree. Standard library only.
"""

TRAFFIC = [
    # name,          sequence,        period_ms, deadline_us, what it reads
    ("tcan_status",  "TcanSeq",       10,        1000, "TCAN2451 INT_1, INT_2, INT_3 (51h..53h)"),
    ("l9966_inputs", "PairSeq",       10,        1000, "L9966 DIG_IN_STAT (E0h) of the chip pair"),
    ("l9966_c_inputs", "CSeq",        10,        1000, "L9966 DIG_IN_STAT (E0h) of chip C"),
    ("l9966_adc",    "PairBurstSeq",  100,       2000, "L9966 ADC results of the chip pair (burst)"),
]
BUS_BUDGET_PCT = 30.0        # bus load in every 10 ms window, all CS lines together
SPI_ISR_BUDGET_PCT = 5.0     # virtual time in Spi and DMA ISRs, every 10 ms window
WINDOW_MS = 10

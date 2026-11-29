### Fab Notes
1. This board stackup is based on [Oshpark's 2-layer HHDC](https://docs.oshpark.com/services/two-layer-hhdc/)
2. Capacitor C5, C6 are optional and generally not required
3. C11, C12, Y1 are only required if you need a high accuracy real-time clock source or timekeeping during deep sleep
4. For very high I2C data rates (uncommon), exchange the 5.1k value for R8, R9 with 3.3k

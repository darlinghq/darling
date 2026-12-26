# V2 known issues

- VT folds the transfers 1, 6, 14 and 15 into ITU_R_709_2, so the 2020 transfer row (14) in vdec_fmt_cicp and vref cannot be reached
  by a decoded frame in V2. V4 needs the reverse mapping (14 and 15 back to ITU_R_2020).

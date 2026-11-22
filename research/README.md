# Comparator sharing experiment

Both designs accept the same scene words and run the same accumulator schedule at the same pipeline latency. The alternative uses raw squared distances and chooses from three coverage predicates. The candidate encodes each predicate in the same fixed interval by changing the accumulator seed. The surrounding synthesizable files are copied byte for byte.

From the project root, use Python 3 and Yosys with ABC. Pass the same Sky130HD typical-corner Liberty to both variants.

```sh
python research/make_unbiased_variant.py ../rayforge-unbiased
python research/prove_comparator_equivalence.py --unbiased ../rayforge-unbiased --work ../proof
python research/compare_mapped_area.py --unbiased ../rayforge-unbiased --work ../mapping --liberty /path/to/sky130-hd.lib
```

The SAT miter checks the initial seed, enabled increments, holds, and all three geometry and shading classification bits. Given a mode and an unencoded 15-bit distance, the miter adds the expected bias and feeds the two states to the two implementations. The one-step difference holds for every modeled input and 15-bit state under modular arithmetic. Classification equivalence applies when the biased state fits without wrap, which is guaranteed by the scan bounds. A scene commits in vertical blank before the next scan reseeds. [Mathematical bounds](../docs/manuscript.md#2-coverage-and-finite-differences)

| Standalone mapping | Standard-cell area |
| --- | ---: |
| Biased recurrence and fixed thresholds | 11,496.0256 µm² |
| Raw recurrence and separate thresholds | 11,568.5952 µm² |
| Savings from bias encoding | 72.5696 µm², 0.627% |

The SAT check passed on the release RTL. The table records the standalone experiment with Yosys 0.66 (`7f8fdfd8d7bc`), ABC at a 39,720 ps delay target and the Sky130HD typical-corner Liberty (25 °C, 1.80 V). The Liberty SHA-256 was `27d24d87f182dd2ccf026d08ec0fc573ad31a2a0a8a4d1b1f4e342be1666b41c`. The Tiny Tapeout build uses its own mapping flow. [Release verification](../docs/verification.md)

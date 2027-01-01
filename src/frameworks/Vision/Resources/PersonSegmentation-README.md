Copyright (C) 2026 Lubos Dolezel

# MediaPipe Selfie Segmentation models

The model weights are distributed under the Apache License, version 2.0.
See [PersonSegmentation-LICENSE.txt](PersonSegmentation-LICENSE.txt) and the
[publisher's confirmation](https://github.com/google-ai-edge/mediapipe/issues/6404).

| Packed resource | Publisher file | Publisher SHA-256 | Packed SHA-256 |
| --- | --- | --- | --- |
| `person-general.pseg` | [General float16/1](https://storage.googleapis.com/mediapipe-models/image_segmenter/selfie_segmenter/float16/1/selfie_segmenter.tflite) | `191ac9529ae506ee0beefa6b2c945a172dab9d07d1e802a290a4e4038226658b` | `212372674e92a2743207ef6f83205847783b3d90016f3843f4aea2fb1dc2cd43` |
| `person-landscape.pseg` | [Landscape float16/1](https://storage.googleapis.com/mediapipe-models/image_segmenter/selfie_segmenter_landscape/float16/1/selfie_segmenter_landscape.tflite) | `490e9ea734313e0de10fa0cd9e3c6133e36ea4db2b7a49bde9ef019f72796b8e` | `2d50ab9e20d76d10670b246f1dee1378db1d91437ceb0e83bece1cdebdc7c805` |

Darling modified these files by translating the operator metadata to its PSEG
format, folding constant conversion and full-spatial reduction into the
runtime's graph representation, and omitting unused TFLite metadata. The
publisher's half-precision weights and biases are preserved bit for bit.

From the source root, with the two publisher files in the current directory:

```sh
python3 -I src/libdarlinginference/tools/pack_model.py selfie_segmenter.tflite src/frameworks/Vision/Resources/person-general.pseg
python3 -I src/libdarlinginference/tools/pack_model.py selfie_segmenter_landscape.tflite src/frameworks/Vision/Resources/person-landscape.pseg
```

PSEG version 2 starts with the magic `PSEG`, the version, the input height,
width and channel count, and the number of records. Integers are unsigned,
little-endian 32-bit words. Each record contains the operation, two input IDs,
the output height, width and channel count, the kernel height and width,
vertical and horizontal strides, and a SAME-padding flag. Tensor 0 is the
input and subsequent IDs are one-based record indices. Convolution records
append IEEE binary16 coefficients, then biases. Ordinary and transposed
filters are in output-channel, kernel-row, kernel-column, input-channel order.
Depthwise filters are in kernel-row, kernel-column, channel order.

# Copyright (C) 2027 Lubos Dolezel
import io
import sys
from pathlib import Path

from PIL import Image, ImageCms, features

root = Path(sys.argv[1])
modes = ("RGB", "RGB", "RGB", "L", "L", "CMYK", "RGB")
names = ("sRGB", "P3", "Adobe", "Gray18", "Gray22", "CMYK-mft2", "RGB-mAB")
profiles = [
    ImageCms.getOpenProfile(io.BytesIO((root / f"profile-{i}-0-0").read_bytes()))
    for i in range(len(modes))
]
checked = 0
failed = 0
worst = (0, "", "", 0)
matrix_worst = 0
for s, input_mode in enumerate(modes):
    image = Image.frombytes(input_mode, (64, 64), (root / f"input-{s}-0-0").read_bytes())
    for d, output_mode in enumerate(modes):
        maximum = 0
        for intent in range(4):
            try:
                transform = ImageCms.buildTransform(
                    profiles[s], profiles[d], input_mode, output_mode,
                    renderingIntent=intent, flags=ImageCms.Flags.NOOPTIMIZE,
                )
                result = Image.new(output_mode, image.size)
                try:
                    transform.apply(image, result)
                except OSError:
                    # Some fixture profiles cannot be reserialized for the output metadata.
                    # Run the same transform into a fresh buffer without attaching metadata.
                    result = Image.new(output_mode, image.size)
                    transform.transform.apply(image.getim(), result.getim())
                reference = result.tobytes()
            except (ImageCms.PyCMSError, OSError) as error:
                print(f"{names[s]} → {names[d]}, intent {intent}: {error}")
                failed += 1
                continue
            actual = (root / f"output-{s}-{d}-{intent}").read_bytes()
            assert len(actual) == len(reference)
            error = max(abs(a - b) for a, b in zip(actual, reference))
            maximum = max(maximum, error)
            if s < 3 and d < 3:
                matrix_worst = max(matrix_worst, error)
            if error > worst[0]:
                worst = (error, names[s], names[d], intent)
            checked += 1
        print(f"{names[s]} → {names[d]}: {maximum}")
print(f"Pillow ImageCms / Little CMS {features.version('littlecms2')}: "
      f"{checked} transforms compared, {failed} unavailable")
print(f"Largest matrix RGB difference: {matrix_worst} codes")
print(f"Largest difference: {worst[0]} codes, {worst[1]} → {worst[2]}, intent {worst[3]}")

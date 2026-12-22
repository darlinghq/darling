# ImageIO HEIF fixtures

These files contain synthetic red, green and blue pixels. They were generated with ImageMagick and `heif-enc` from libheif 1.23.7.

```sh
magick -size 64x48 xc:none -fill red -draw 'rectangle 0,0 31,47' -fill blue -draw 'rectangle 32,24 63,47' rgba.png
magick -size 80x64 xc:lime green.png
magick -size 64x48 gradient:red-blue -depth 16 PNG48:wide.png
heif-enc -L --rotate-cw 90 --color-profile compatible -o Rotated.heic rgba.png
heif-enc -L --color-profile compatible -o PrimarySecond.heic rgba.png green.png
heif-enc -q 95 -b 10 --color-profile compatible -o Wide.heic wide.png
heif-enc -A -L -o Plain.avif rgba.png
```

In `Rotated.heic`, the major brand in the file type box (`ftyp`) was changed to `mif1`, retaining the HEVC compatible brand. In `PrimarySecond.heic`, the 16-bit item ID in the primary item box (`pitm`) was changed from 1 to 3 to select the second image. The test takes the fixture directory as its only argument.

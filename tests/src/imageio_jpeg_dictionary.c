// CFLAGS: -framework CoreFoundation -framework ImageIO
// kCGImagePropertyJPEGDictionary must be a CFString of its own. Apple does not
// document its value; "{JPEG}" is a guess. Prints OK, or FAIL with a non-zero
// exit status.
#include <ImageIO/ImageIO.h>
#include <stdio.h>

int main(void) {
    if (kCGImagePropertyJPEGDictionary == NULL ||
        !CFEqual(kCGImagePropertyJPEGDictionary, CFSTR("{JPEG}")) ||
        CFEqual(kCGImagePropertyJPEGDictionary, kCGImagePropertyJFIFDictionary)) {
        printf("FAIL: kCGImagePropertyJPEGDictionary\n");
        return 1;
    }
    printf("OK\n");
    return 0;
}

# libxml2: link-only (NSXML* classes are excluded from Foundation; other references abort by name).
library libxml2
install /usr/lib/libxml2.2.dylib
# version: Darling's tree sets none for this library; 10.9.0 10.0.0 is the scheme of the system libxml2.2 that a program would record (enforced by dyld3); not from a file.
version 10.9.0 10.0.0
loadonly
claim ^(xml|html|sax|docb)[A-Za-z]

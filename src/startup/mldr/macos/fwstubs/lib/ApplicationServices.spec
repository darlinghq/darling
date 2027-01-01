# The umbrella ApplicationServices. Today it re-exports HIServices only. CoreGraphics, CoreText, ColorSync and ATS are separate libraries: when they are in the
# lib folder they are added here as `reexport` lines, at the paths Darling gives them, so that a program that links ApplicationServices finds them.
library ApplicationServices
install /System/Library/Frameworks/ApplicationServices.framework/Versions/A/ApplicationServices
version 48.0.0 1.0.0
reexport HIServices PrintCore

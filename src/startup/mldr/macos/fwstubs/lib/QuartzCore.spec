# QuartzCore: link-only for the window (opt-in layers: CADisplayLink, CALayer in NSView/NSWindow, no default wantsLayer). Classes are roots that abort per message; functions abort; k names are stand-in objects.
library QuartzCore
install /System/Library/Frameworks/QuartzCore.framework/Versions/A/QuartzCore
# version: Darling's frameworks/dev-stubs/QuartzCore/CMakeLists.txt sets 1.0.0; 1.11.0 is kept for the same reason as in IOKit.spec (not from a file).
version 1.11.0 1.0.0
objc
rule object ^k[A-Z]
claim ^(CAAction|CAAnimation|CAAnimationGroup|CAAnimationInternal|CABackdropLayer|CABase|CAChameleonLayer|CAConstraintLayoutManager|CAContext|CADisplayLink|CAEAGLLayer|CAEDRMetadata|CAEDRMetadataInternal|CAEmitterCell|CAEmitterLayer|CAFilter|CAFrameRateRange|CAGradientLayer|CAKeyedCoding|CALayer|CALayerContext|CALayerHost|CALayerInternal|CALayerPlane|CAMediaTiming|CAMediaTimingFunction|CAMetalDisplayLink|CAMetalDrawable|CAMetalDrawableGLProbe|CAMetalDrawableInternal|CAMetalLayer|CAMetalLayerInternal|CAMetalLayerSurface|CAMetalLogLimiter|CAMetalZeroCopy|CAOpenGLLayer|CAPathSegments|CAPresentationModifier|CARemoteContextProtocol|CARemoteLayerClient|CARemoteLayerPrivate|CARemoteLayerServer|CARenderer|CAReplicatorLayer|CARetire|CAScrollLayer|CAShapeLayer|CASpringAnimation|CATextLayer|CATiledLayer|CATransaction|CATransactionGroup|CATransactionPrivate|CATransform3D|CATransformLayer|CATransition|CAValueFunction|CAWindowOpenGLContext)$|^CA[A-Z]|^kCA

// The documented IKImageView API, shared by IKImageView and IKImageView2:
// https://developer.apple.com/documentation/quartz/ikimageview
// Missing: imageCorrection, setImageCorrection: and crop: (there is no selection to crop).
// They are left to forwarding, so that a run of an application shows their use.
// The rectangle conversions give bounding boxes.
- (void)setImage:(CGImageRef)image imageProperties:(NSDictionary *)metaData;
- (void)setImageWithURL:(NSURL *)url;
- (CGImageRef)image;
- (NSSize)imageSize;
- (NSDictionary *)imageProperties;

- (CGFloat)zoomFactor;
- (void)setZoomFactor:(CGFloat)zoomFactor;
- (void)setImageZoomFactor:(CGFloat)zoomFactor centerPoint:(NSPoint)centerPoint;
- (void)zoomImageToFit:(id)sender;
- (void)zoomImageToActualSize:(id)sender;
- (void)zoomImageToRect:(NSRect)rect;
- (void)zoomIn:(id)sender;
- (void)zoomOut:(id)sender;

- (CGFloat)rotationAngle;
- (void)setRotationAngle:(CGFloat)rotationAngle;
- (void)setRotationAngle:(CGFloat)rotationAngle centerPoint:(NSPoint)centerPoint;
- (void)rotateImageLeft:(id)sender;
- (void)rotateImageRight:(id)sender;
- (void)flipImageHorizontal:(id)sender;
- (void)flipImageVertical:(id)sender;

- (void)scrollToPoint:(NSPoint)point;
- (void)scrollToRect:(NSRect)rect;
- (NSPoint)convertViewPointToImagePoint:(NSPoint)viewPoint;
- (NSRect)convertViewRectToImageRect:(NSRect)viewRect;
- (NSPoint)convertImagePointToViewPoint:(NSPoint)imagePoint;
- (NSRect)convertImageRectToViewRect:(NSRect)imageRect;

- (BOOL)autoresizes;
- (void)setAutoresizes:(BOOL)autoresizes;
- (BOOL)hasHorizontalScroller;
- (void)setHasHorizontalScroller:(BOOL)flag;
- (BOOL)hasVerticalScroller;
- (void)setHasVerticalScroller:(BOOL)flag;
- (BOOL)autohidesScrollers;
- (void)setAutohidesScrollers:(BOOL)flag;
- (NSColor *)backgroundColor;
- (void)setBackgroundColor:(NSColor *)color;

// Stored only: Darling has no tools, edit panel, drag and drop or overlay drawing here.
- (NSString *)currentToolMode;
- (void)setCurrentToolMode:(NSString *)mode;
- (id)delegate;
- (void)setDelegate:(id)delegate;
- (BOOL)supportsDragAndDrop;
- (void)setSupportsDragAndDrop:(BOOL)flag;
- (BOOL)editable;
- (void)setEditable:(BOOL)flag;
- (BOOL)doubleClickOpensImageEditPanel;
- (void)setDoubleClickOpensImageEditPanel:(BOOL)flag;
- (void)setOverlay:(CALayer *)layer forType:(NSString *)layerType;
- (CALayer *)overlayForType:(NSString *)layerType;

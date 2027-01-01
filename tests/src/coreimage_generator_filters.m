// CFLAGS: -framework Foundation -framework CoreImage -framework CoreGraphics
//
// Generators, gradients and crop. Attributes, defaults, extents and pixel values were observed on macOS 26.7.3
// through the public API with the software renderer; pixels are compared in sRGB, within 2 of 255.
#import "coreimage_filter_harness.h"

static const Case cases[] = {
    {"attributes CIConstantColorGenerator",
        "Color=c(1,0,0,1); {FilterAvailable_Mac=10.4;FilterAvailable_iOS=5;FilterCategories=[BuiltIn,Generator,HighDynamicRange,StillImage,Video];FilterDisplayName=Constant Color;FilterName=CIConstantColorGenerator;inputColor={Class=CIColor;Default=c(1,0,0,1);DisplayName=Color;Type=Color;};}"},
    {"attributes CILinearGradient",
        "Point0=v(0,0,);Point1=v(200,200,);Color0=c(1,1,1,1);Color1=c(0,0,0,1); {FilterAvailable_Mac=10.4;FilterAvailable_iOS=5;FilterCategories=[BuiltIn,Gradient,HighDynamicRange,StillImage,Video];FilterDisplayName=Linear Gradient;FilterName=CILinearGradient;inputColor0={Class=CIColor;Default=c(1,1,1,1);DisplayName=Color 0;Type=Color;};inputColor1={Class=CIColor;Default=c(0,0,0,1);DisplayName=Color 1;Type=Color;};inputPoint0={Class=CIVector;Default=v(0,0,);DisplayName=Point 0;Type=Position;};inputPoint1={Class=CIVector;Default=v(200,200,);DisplayName=Point 1;Type=Position;};}"},
    {"attributes CISmoothLinearGradient",
        "Point0=v(0,0,);Point1=v(200,200,);Color0=c(1,1,1,1);Color1=c(0,0,0,1); {FilterAvailable_Mac=10.10;FilterAvailable_iOS=6;FilterCategories=[BuiltIn,Gradient,HighDynamicRange,StillImage,Video];FilterDisplayName=Smooth Linear Gradient;FilterName=CISmoothLinearGradient;inputColor0={Class=CIColor;Default=c(1,1,1,1);DisplayName=Color 0;Type=Color;};inputColor1={Class=CIColor;Default=c(0,0,0,1);DisplayName=Color 1;Type=Color;};inputPoint0={Class=CIVector;Default=v(0,0,);DisplayName=Point 0;Type=Position;};inputPoint1={Class=CIVector;Default=v(200,200,);DisplayName=Point 1;Type=Position;};}"},
    {"attributes CIRadialGradient",
        "Center=v(150,150,);Radius0=5;Radius1=100;Color0=c(1,1,1,1);Color1=c(0,0,0,1); {FilterAvailable_Mac=10.4;FilterAvailable_iOS=5;FilterCategories=[BuiltIn,Gradient,HighDynamicRange,StillImage,Video];FilterDisplayName=Radial Gradient;FilterName=CIRadialGradient;inputCenter={Class=CIVector;Default=v(150,150,);DisplayName=Center;Type=Position;};inputColor0={Class=CIColor;Default=c(1,1,1,1);DisplayName=Color 0;Type=Color;};inputColor1={Class=CIColor;Default=c(0,0,0,1);DisplayName=Color 1;Type=Color;};inputRadius0={Class=NSNumber;Default=5;DisplayName=Radius 1;Min=0;SliderMax=800;SliderMin=0;Type=Distance;};inputRadius1={Class=NSNumber;Default=100;DisplayName=Radius 2;Min=0;SliderMax=800;SliderMin=0;Type=Distance;};}"},
    {"attributes CICheckerboardGenerator",
        "Center=v(150,150,);Color0=c(1,1,1,1);Color1=c(0,0,0,1);Width=80;Sharpness=1; {FilterAvailable_Mac=10.4;FilterAvailable_iOS=5;FilterCategories=[BuiltIn,Generator,HighDynamicRange,StillImage,Video];FilterDisplayName=Checkerboard;FilterName=CICheckerboardGenerator;inputCenter={Class=CIVector;Default=v(150,150,);DisplayName=Center;Type=Position;};inputColor0={Class=CIColor;Default=c(1,1,1,1);DisplayName=Color 0;Type=Color;};inputColor1={Class=CIColor;Default=c(0,0,0,1);DisplayName=Color 1;Type=Color;};inputSharpness={Class=NSNumber;Default=1;DisplayName=Sharpness;Max=1;Min=0;SliderMax=1;SliderMin=0;Type=Scalar;};inputWidth={Class=NSNumber;Default=80;DisplayName=Width;SliderMax=800;SliderMin=0;Type=Distance;};}"},
    {"attributes CIStripesGenerator",
        "Center=v(150,150,);Color0=c(1,1,1,1);Color1=c(0,0,0,1);Width=80;Sharpness=1; {FilterAvailable_Mac=10.4;FilterAvailable_iOS=5;FilterCategories=[BuiltIn,Generator,HighDynamicRange,StillImage,Video];FilterDisplayName=Stripes;FilterName=CIStripesGenerator;inputCenter={Class=CIVector;Default=v(150,150,);DisplayName=Center;Type=Position;};inputColor0={Class=CIColor;Default=c(1,1,1,1);DisplayName=Color 0;Type=Color;};inputColor1={Class=CIColor;Default=c(0,0,0,1);DisplayName=Color 1;Type=Color;};inputSharpness={Class=NSNumber;Default=1;DisplayName=Sharpness;Max=1;Min=0;SliderMax=1;SliderMin=0;Type=Scalar;};inputWidth={Class=NSNumber;Default=80;DisplayName=Width;SliderMax=800;SliderMin=0;Type=Distance;};}"},
    {"attributes CICrop",
        "Image=nil;Rectangle=v(infinite); {FilterAvailable_Mac=10.4;FilterAvailable_iOS=5;FilterCategories=[BuiltIn,GeometryAdjustment,HighDynamicRange,StillImage,Video];FilterDisplayName=Crop;FilterName=CICrop;inputImage={Class=CIImage;DisplayName=Image;Type=Image;};inputRectangle={Class=CIVector;Default=v(infinite);DisplayName=Rectangle;Identity=v(infinite);Type=Rectangle;};}"},
    {"CIConstantColorGenerator at=0,0/100,100",
        "inf | 255 0 0 255 | 255 0 0 255"},
    {"CIConstantColorGenerator Color=c(0.2,0.4,0.6,0.5) at=0,0",
        "inf | 25 51 76 128"},
    {"CILinearGradient at=0,0/50,50/100,100/300,300",
        "inf | 255 255 255 255 | 224 224 224 255 | 187 187 187 255 | 0 0 0 255"},
    {"CILinearGradient Point0=v(2,2) Point1=v(30,10) Color0=c(0.2,0.9,0.1,0.5) Color1=c(0.9,0.1,0.3,1) at=0,0/10,5/20,8/40,2",
        "inf | 25 115 13 128 | 111 113 37 167 | 175 94 58 213 | 229 25 76 255"},
    {"CISmoothLinearGradient at=0,0/50,50/100,100/300,300",
        "inf | 255 255 255 255 | 236 236 236 255 | 187 187 187 255 | 0 0 0 255"},
    {"CISmoothLinearGradient Point0=v(2,2) Point1=v(30,10) Color0=c(0.2,0.9,0.1,0.5) Color1=c(0.9,0.1,0.3,1) at=0,0/10,5/20,8/40,2",
        "inf | 25 115 13 128 | 94 115 32 157 | 188 86 63 223 | 229 25 76 255"},
    {"CIRadialGradient at=150,150/200,150/230,150/0,0",
        "inf | 255 255 255 255 | 191 191 191 255 | 125 125 125 255 | 0 0 0 255"},
    {"CIRadialGradient Center=v(10,10) Radius0=2 Radius1=8 Color0=c(0.2,0.9,0.1,1) Color1=c(0.9,0.1,0.3,0) at=10,10/13,10/16,12/30,30",
        "2,2,16,16 | 51 229 25 255 | 38 171 19 190 | 9 40 4 44 | 0 0 0 0"},
    {"CICheckerboardGenerator at=0,0/100,100/200,200/160,80",
        "inf | 255 255 255 255 | 255 255 255 255 | 255 255 255 255 | 0 0 0 255"},
    {"CICheckerboardGenerator Center=v(3,3) Width=5 Sharpness=1 at=0,0/3,3/7,3/8,8",
        "inf | 255 255 255 255 | 255 255 255 255 | 255 255 255 255 | 255 255 255 255"},
    {"CIStripesGenerator at=0,0/100,0/200,0/160,0",
        "inf | 0 0 0 255 | 255 255 255 255 | 0 0 0 255 | 0 0 0 255"},
    {"CIStripesGenerator Center=v(3,3) Width=5 Sharpness=0.5 at=0,0/3,0/7,0/8,0",
        "inf | 255 255 255 255 | 128 128 128 255 | 128 128 128 255 | 229 229 229 255"},
    {"CICrop Image=G() Rectangle=v(1,2,4,3) at=0,0/1,2/4,4/5,5",
        "1,2,4,3 | 0 0 0 0 | 92 22 216 255 | 181 211 115 255 | 0 0 0 0"},
    {"CICrop Image=I(0.5,0.5,0.5,1) Rectangle=v(1,2,4,3) at=1,2/6,6",
        "1,2,4,3 | 127 127 127 255 | 0 0 0 0"},
    {"CICrop Image=G() at=0,0/3,4",
        "0,0,8,8 | 77 115 203 255 | 144 198 44 255"},
    {"CICrop Image=nil Rectangle=v(1,2,4,3) at=0,0",
        "nil"},
    {"CICrop Image=E() Rectangle=v(1,2,4,3) at=0,0",
        "null | 0 0 0 0"},
};

int main(int argc, char **argv)
{
    return harness(argc, argv, cases, sizeof(cases) / sizeof(cases[0]));
}

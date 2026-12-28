// SPDX-License-Identifier: GPL-3.0-only
// The project API of the macOS PhotosUI framework: constants, type descriptions, and the coding of project objects.
// Every check passes on macOS 26.
#import <AppKit/AppKit.h>
#import <Photos/Photos.h>
#import <PhotosUI/PhotosUI.h>
#import <objc/message.h>

static int failures;
#define CHECK(condition) do { \
    BOOL passed = (condition); \
    printf("%s: %s\n", passed ? "ok" : "FAIL", #condition); \
    failures += !passed; \
} while (0)

// Photos makes the project objects, and -init is not public. An empty object is enough to test their coding.
static id makeEmpty(Class class)
{
    return ((id (*)(id, SEL))objc_msgSend)([class alloc], sel_registerName("init"));
}

static id decoded(id object)
{
    NSData *data = [NSKeyedArchiver archivedDataWithRootObject:object requiringSecureCoding:YES error:NULL];
    return data ? [NSKeyedUnarchiver unarchivedObjectOfClass:[object class] fromData:data error:NULL] : nil;
}

int main(void)
{
    @autoreleasepool {
        CHECK([PHProjectTypeUndefined isEqual:@"PHProjectTypeUndefined"]);
        CHECK([PHProjectCategoryBook isEqual:@"book"]);
        CHECK([PHProjectCategoryCalendar isEqual:@"calendar"]);
        CHECK([PHProjectCategoryCard isEqual:@"card"]);
        CHECK([PHProjectCategoryPrints isEqual:@"prints"]);
        CHECK([PHProjectCategorySlideshow isEqual:@"slideshow"]);
        CHECK([PHProjectCategoryWallDecor isEqual:@"walldecor"]);
        CHECK([PHProjectCategoryOther isEqual:@"other"]);
        CHECK([PHProjectCategoryUndefined isEqual:@"undefined"]);
        CHECK(PHProjectCreationSourceProject == 20 && PHProjectCreationSourceProjectExtension == 26);

        PHProjectTypeDescription *sub = [[PHProjectTypeDescription alloc] initWithProjectType:@"sub" title:@"Sub"
                                                                                  description:nil image:nil];
        PHProjectTypeDescription *type = [[PHProjectTypeDescription alloc] initWithProjectType:@"type" title:@"Title"
            description:@"Text" image:nil subtypeDescriptions:@[sub]];
        CHECK([type.projectType isEqual:@"type"] && [type.localizedTitle isEqual:@"Title"]);
        CHECK([type.localizedDescription isEqual:@"Text"] && type.localizedAttributedDescription == nil);
        CHECK(type.image == nil && type.subtypeDescriptions.count == 1);
        CHECK(sub.subtypeDescriptions.count == 0 && !sub.canProvideSubtypes);
        PHProjectTypeDescription *lazy = [[PHProjectTypeDescription alloc] initWithProjectType:@"lazy" title:@"Lazy"
            description:nil image:nil canProvideSubtypes:YES];
        CHECK(lazy.canProvideSubtypes && lazy.subtypeDescriptions.count == 0);
        PHProjectTypeDescription *copy = decoded(type);
        CHECK([copy.projectType isEqual:@"type"] && [copy.localizedDescription isEqual:@"Text"]);
        CHECK([copy.subtypeDescriptions.firstObject.projectType isEqual:@"sub"]);

        for (Class class in @[PHProjectAssetElement.class, PHProjectTextElement.class, PHProjectJournalEntryElement.class,
                 PHProjectMapElement.class])
            CHECK([class superclass] == PHProjectElement.class);

        // Objects without a required value do not decode; the others do.
        CHECK(decoded(makeEmpty(PHProjectTextElement.class)) == nil);
        CHECK(decoded(makeEmpty(PHProjectJournalEntryElement.class)) == nil);
        CHECK(decoded(makeEmpty(PHProjectAssetElement.class)) == nil);
        CHECK(decoded(makeEmpty(PHProjectSection.class)) == nil);
        PHProjectTextElement *text = makeEmpty(PHProjectTextElement.class);
        [text setValue:@"words" forKey:@"text"];
        PHProjectTextElement *textCopy = decoded(text);
        CHECK([textCopy.text isEqual:@"words"]);
        PHProjectJournalEntryElement *entry = makeEmpty(PHProjectJournalEntryElement.class);
        [entry setValue:[NSDate dateWithTimeIntervalSinceReferenceDate:5] forKey:@"date"];
        CHECK(decoded(entry) == nil);
        [entry setValue:text forKey:@"textElement"];
        PHProjectJournalEntryElement *entryCopy = decoded(entry);
        CHECK(entryCopy.date.timeIntervalSinceReferenceDate == 5 && [entryCopy.textElement.text isEqual:@"words"]);
        [entry setValue:nil forKey:@"date"];
        CHECK(decoded(entry) == nil);
        PHCloudIdentifier *cloud = [[PHCloudIdentifier alloc] initWithStringValue:@"A:B:C"];
        CHECK([cloud.stringValue isEqual:@"A:B:C"] && [decoded(cloud) isEqual:cloud] && [[cloud copy] isEqual:cloud]);
        PHCloudIdentifier *notFound = PHCloudIdentifier.notFoundIdentifier;
        CHECK([notFound.stringValue isEqual:@"::"] && decoded(notFound) == nil);
        for (NSString *string in @[@"", @"plain", @"::", @"A::C", @":B:C"])
            CHECK([[PHCloudIdentifier alloc] initWithStringValue:string] == nil);
        CHECK([[[PHCloudIdentifier alloc] initWithStringValue:@"A:B"].stringValue isEqual:@"A:B:"]);
        PHProjectAssetElement *asset = makeEmpty(PHProjectAssetElement.class);
        [asset setValue:cloud forKey:@"cloudAssetIdentifier"];
        PHProjectAssetElement *assetCopy = decoded(asset);
        CHECK([assetCopy.cloudAssetIdentifier isEqual:cloud]);
        PHProjectRegionOfInterest *region = makeEmpty(PHProjectRegionOfInterest.class);
        [region setValue:@"face" forKey:@"identifier"];
        [asset setValue:@[region] forKey:@"regionsOfInterest"];
        assetCopy = decoded(asset);
        CHECK([assetCopy.regionsOfInterest.firstObject.identifier isEqual:@"face"]);
        entry = makeEmpty(PHProjectJournalEntryElement.class);
        [entry setValue:NSDate.date forKey:@"date"];
        [entry setValue:asset forKey:@"assetElement"];
        entryCopy = decoded(entry);
        CHECK([entryCopy.assetElement.cloudAssetIdentifier isEqual:cloud] && entryCopy.textElement == nil);
        PHProjectSection *section = makeEmpty(PHProjectSection.class);
        PHProjectSectionContent *content = makeEmpty(PHProjectSectionContent.class);
        [content setValue:@[text, asset] forKey:@"elements"];
        [section setValue:@[content] forKey:@"sectionContents"];
        PHProjectSection *sectionCopy = decoded(section);
        NSArray *elements = sectionCopy.sectionContents.firstObject.elements;
        CHECK([elements.firstObject isKindOfClass:PHProjectTextElement.class]);
        CHECK([elements.lastObject isKindOfClass:PHProjectAssetElement.class]);

        PHProjectInfo *info = decoded(makeEmpty(PHProjectInfo.class));
        CHECK(info != nil && info.creationSource == PHProjectCreationSourceUndefined && info.sections == nil);
        PHProjectMapElement *map = decoded(makeEmpty(PHProjectMapElement.class));
        CHECK(map != nil && map.mapType == MKMapTypeStandard && map.annotations == nil);
        CHECK(decoded(makeEmpty(PHProjectSectionContent.class)) != nil);
        CHECK(decoded(makeEmpty(PHProjectRegionOfInterest.class)) != nil);
    }
    printf(failures ? "FAIL: %d\n" : "PASS\n", failures);
    return failures != 0;
}

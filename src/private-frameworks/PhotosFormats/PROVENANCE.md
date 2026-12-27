# PhotosFormats.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Superclasses and constants were read with the public Objective-C runtime and `dlsym` on macOS 26.7.3 (x86_64, hosted
runner): [run 52010685224](https://github.com/cristim/darling/actions/runs/52010685224).

| Fact | Status |
|---|---|
| Names of the classes and constants | from the imported names, measured |
| Names of the superclasses `PFAssetAdjustments`, `PFImageMetadataChangePolicy`, `PFMetadataBuilder`, which no program was seen to import | measured |
| Superclasses of these three | unknown, `NSObject` here |
| Superclass of each imported class, text of each string constant | measured |
| Methods of the classes | unknown, they are stubs that log every message that `NSObject` does not have |
| Results of the four other functions | measured for the inputs of `tests/src/photosformats_functions.m` ([run 52015790157](https://github.com/cristim/darling/actions/runs/52015790157), [run 52017909311](https://github.com/cristim/darling/actions/runs/52017909311), [run 52018425039](https://github.com/cristim/darling/actions/runs/52018425039), [run 52020602847](https://github.com/cristim/darling/actions/runs/52020602847)), the rules between them are inferred |
| A web address with the path of a library or of the trash | not measured, NO here |
| Arguments and result types of the four `PFVideoAVCFObjectBuilder` functions | unknown; they are stubs that log the call and return NULL, which assumes that the result is an object |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |

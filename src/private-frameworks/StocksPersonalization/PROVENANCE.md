# StocksPersonalization.framework provenance

There is no public documentation. The two settings, the class `Assembly` and its conformance to
`TeaFoundation.BundleAssemblyType` come from the names that an application imports. No Apple binary was inspected.

The framework's place in `/System/iOSSupport` also comes from the import records.

The assembly registers nothing: no service of the framework is among the imported names. That it also conforms to
`AssemblyType`, through which a container loads it, is a guess that follows Darling's `TeaFoundation`. The settings'
keys (the names of the properties), that both are off, dylib versions `1.0.0` and 64-bit only are guesses.

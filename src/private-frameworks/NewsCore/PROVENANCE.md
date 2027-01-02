# NewsCore.framework provenance

There is no public documentation. The names come from the import records of News and Stocks. Behavior was observed with `dlsym`,
public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted runner). No headers, instruction listings, or
method or instance variable lists were read.

| Fact | Status |
|---|---|
| Superclasses of the 69 imported classes and of the four others | measured, [run 52032006205](https://github.com/cristim/darling/actions/runs/52032006205) and [run 52038952467](https://github.com/cristim/darling/actions/runs/52038952467) |
| Text of the 57 strings | measured, [run 52032006205](https://github.com/cristim/darling/actions/runs/52032006205) and [run 52038655472](https://github.com/cristim/darling/actions/runs/52038655472) |
| Results of the functions in `NewsCoreFunctions.m`, except the stubs | measured with chosen arguments, [run 52037891439](https://github.com/cristim/darling/actions/runs/52037891439); `FCRandom` and the group with a timeout, [run 52038655472](https://github.com/cristim/darling/actions/runs/52038655472); queues, classes and a time that is over, [run 52039617340](https://github.com/cristim/darling/actions/runs/52039617340). The calls of runs 52037891439 and 52039617340 to these functions, built on the Mac, gave the same results as macOS, except for the next row and for `FCBundle`, which was not in a framework there, [run 52040013216](https://github.com/cristim/darling/actions/runs/52040013216) |
| Object of `FCURLForContainerizedUserAccountCachesDirectory` | macOS gives the same one each time, here it is a new one |
| Quality of service classes | on Darling threads have none, so they have no effect there |
| The caller does not own the returned URLs and user defaults | measured, run 52039617340; for the other objects it follows from the naming convention |
| Their signatures | inferred from the names and confirmed by sensible results |
| `FCRandom` is `random()` divided by 2^31 - 1 | measured, run 52038655472 |
| `FCCheckedDynamicCast` | no difference from `FCDynamicCast` was seen; there may be one |
| Which account actions the numbers 3 and 6 stand for | unknown; the numbers from -2 to 24 were measured |
| Places in the home directory | measured with a command line tool; that they are in `NSHomeDirectory()` in a sandboxed app too is a guess |
| `FCURLForContainerizedUserAccountHomeDirectory` and `...CachesDirectory` in a process with a bundle | Darling has no sandbox, so they give `~/Library/Containers/<identifier>/Data/Library` and its `Caches`, not created, and nil for an identifier that is no plain file name or when something else than a directory, such as a link, is on the way |
| The 12 log objects | on macOS they are empty until the framework is used; here they are made at once. Subsystem and categories are guesses |
| Methods of the classes | mostly unknown; except for `FCOperation` and `FCTaskScheduler` below, they are stubs that log every message that their superclass does not have |
| `FCTaskScheduler` (`+lowPriorityQueue`, `+scheduleLowPriorityBlock:`, `+pushHighPriorityTaskInFlight`, `+popHighPriorityTaskInFlight`) | `+lowPriorityQueue`, `+scheduleLowPriorityBlock:`, and `+pushHighPriorityTaskInFlight` observed at runtime (`+popHighPriorityTaskInFlight` inferred by symmetry); returning a serial utility queue, dispatching scheduled blocks onto it, and treating push/pop as no-ops are guesses from the names |
| `NSArray` (`-fc_subarrayUpToCountInclusive:`, `-fc_containsObjectPassingTest:`) | selector names observed at runtime; returning an immutable prefix of at most `count` elements and testing elements with short-circuiting predicate evaluation are guesses from the names |
| `NSOperationQueue` (`+fc_sharedConcurrentQueue`) | selector name observed at runtime; returning a singleton concurrent `NSOperationQueue` with `NSOperationQueueDefaultMaxConcurrentOperationCount` is a guess from the name |
| `FCAppleAccount` (`+sharedAccount`), `FCAccountActionQueue` (`-initWithFileURL:`) | selector names observed at runtime; one shared object and keeping the URL are guesses from the names. Their other methods are still stubs |
| `NSDate` (`-fc_isEarlierThan:`), `NSProcessInfo` (`-fc_processLaunchDate`) | selector names observed at runtime; a strict comparison that is NO for nil is a guess from the name. `-fc_processLaunchDate` gives nil on purpose and logs that it is a stub: News compares file dates with it, apparently to remove older files, in a directory that is not known |
| `NSURLRequest` (`+setupFeldsparUserAgent`) | selector name observed at runtime; what it sets up is unknown, it logs that it is a stub. That it is in NewsCore is a guess |
| `FCOperation` | on macOS an operation of this class finishes without doing anything (run 52039617340). What it calls in its subclasses is unknown; here they log that they are stubs and are canceled |
| `FCAggregateFetchResultWithFetchResults`, `FCUpdateSharedAudioPlaybackState`, `FCThumbnailForHeadlineMinimumSize`, `FCURLForContainerizedUserAccountDocumentDirectory` | unknown, they log the call and return nil. With nil or an empty list the first and the last crash on macOS, the third gives nil, the second was not called |
| `FCPersonalizationBaselineClicksMultiplerForTagID` | unknown, it crashes on macOS without the objects of News. Here it logs the call and returns 1; that it returns a number is a guess from the name |
| Two Swift names (`NewsCore.Assembly` and its conformance to `TeaFoundation.BundleType`) | missing, they need TeaFoundation |
| Dylib versions `1.0.0`, 64-bit only | guess |

// Only the cases Photos imports; the SDK's PhotosIntelligence.tbd lists more, for which init(rawValue:) gives nil.
// GUESS: the raw values are the case names.
public enum MemoryLaunchType: String {
	case createButton
	case siriAppIntent
	case unknown
}

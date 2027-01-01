# The Apple Event Manager, as a part of CoreServices (Darling's layout). The tables of handlers are real (real/ae_table.c); nothing can be delivered, and everything
# that builds, sends or reads a descriptor ends the program with its name.
library AE
install /System/Library/Frameworks/CoreServices.framework/Versions/A/Frameworks/AE.framework/Versions/A/AE
version 1.0.0 1.0.0
source ../real/ae_table.c
source ../real/ae_misc.c
real _MixedModeCallable _AEProcessQueuedEvent AEInstallEventHandler AERemoveEventHandler AEGetEventHandler AEInstallSpecialHandler AERemoveSpecialHandler AEGetSpecialHandler
# The descriptor functions are loud for now. HIToolbox calls them only on the quit command (CarbonEventLoop.c:369-384, _HISendQuitAppleEvent) and in GetEventParameter when the
# asked type differs from the stored one (CarbonEventTargets.c:624-635): never on the window path. _AEReceiveEvent only from the quit from the window system (:381).
func AEGetAttributePtr AESendMessage AECoercePtr AECreateAppleEvent AECreateDesc AEDisposeDesc AEGetDescData AEGetDescDataSize _AEReceiveEvent

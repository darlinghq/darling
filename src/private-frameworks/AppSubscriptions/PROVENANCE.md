# AppSubscriptions

A private framework: Apple documents nothing of it. The names and types are those of the Swift symbols that
applications import; names that no application imports are not here. No Apple binary was disassembled or listed, and
no `.swiftinterface` or SDK header was read.

GUESS: the fields of the four types are not known, so each keeps the keyed object it was decoded from and
encodes it again. The consent that UserSubscriptionContextData asks for is AppAnalytics' default.

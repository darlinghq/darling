# TelephonyUI

A private framework: Apple documents nothing of it. The names and types are those of the Swift symbols that
applications import; names that no application imports are not here. No Apple binary was disassembled or listed, and
no `.swiftinterface` or SDK header was read.

GUESS: TaskQueue runs one closure at a time, in the order they were submitted.
The public initializer is not a name that applications import; without it no queue could be made or tested.

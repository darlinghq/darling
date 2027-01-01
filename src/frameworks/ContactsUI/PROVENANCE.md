# ContactsUI provenance notes

- `sCNUIConvertABPersonToCNContact`: the name comes from the import records of an application; a web search found
  nothing about it and no Apple binary was inspected. Two black-box runs on macOS 26.7.3 (Intel) used the runtime
  only. The [first](https://github.com/cristim/darling/actions/runs/52206085055) (`dlopen`, `dlsym`, memory protection)
  showed that the symbol is data that is not writable, and that its value is not zero and does not point into executable
  memory. The [second](https://github.com/cristim/darling/actions/runs/52209086279) showed that the value is a global block (`__NSGlobalBlock__`) and that
  calling it with nil gives nil. In that second run the probe hung while creating the `ABPerson`, so the block was only
  called with nil, and the argument and result types and the fields that are carried over remain guesses.

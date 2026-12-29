# CorePDF provenance

CorePDF is a private framework without public documentation, and WebKit does not declare these
functions. Their names are those that programs import. Signatures and behaviour were found by
calling each function on macOS 26 with PDF pages made for the purpose; no Apple binary, header
or symbol list was read. The text itself is read as ISO 32000-1 describes.

- The integer widths of the node type, counts, z and indices are assumed to be `CFIndex`.
- Known differences: macOS groups lines into more than one column and orders columns one after
  the other; images and filled shapes get nodes of type 258 and a place in the character
  indices there, and none here; character bounds come from the font dictionary's ascent and
  descent. z counts UTF-16 units. For a
  font whose Differences name f_i and u1D400, macOS reports 1 character with z 0; ours reports 4
  with z 3.

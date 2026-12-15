# The hand-written parameter reader, kept for `test_params.py`

`Params.cpp` and `header.h` are exact copies of `core/src/Params.cpp` and `core/src/header.h` as they were just before
the parameter table `params.def` replaced the hand-written reader (November 2026, commit 545bc26 of the development
history). `core/tests/test_params.py` builds both readers and checks that they treat every deck in the same way. Do
not edit these files; nothing else uses them.

The licence is that of the files in `core/src`: `header.h` comes from mechanobio_bone_2 (Apache-2.0, see `NOTICE`),
`Params.cpp` is SilicoGraft's own (AGPL-3.0).

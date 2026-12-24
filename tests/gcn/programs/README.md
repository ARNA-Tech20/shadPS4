# Shader recompiler checks

Local tools for checking the GCN recompiler against the instruction set. They need Linux, a Vulkan
driver (lavapipe is enough), `spirv-val` and, for the scripts, `llvm-mc`. They are not part of the
CMake test targets.

- `reference.cpp`: runs a single instruction on the GPU with many inputs and compares the result with
  a formula on the CPU. Links against the sources of `shadps4_gcn_test`.
- `pipeline.cpp`: runs whole programs through `TranslateProgram`, validates the SPIR-V and compares
  the first four dwords written by the program (`RUN=1`, `WG=4` for the control flow programs).
- `gen*.py`: write programs for shared memory, buffer atomics, EXEC scopes, branches and images.
  `mk.py in.s out.txt` assembles them.

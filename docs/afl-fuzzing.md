# AFL++ command line fuzzing

Build the command line tool with AFL++ instrumentation in a separate build
directory. The example paths below are for the unified maintainer container.

```bash
cmake -S /workspace/iccDEV/Build/Cmake -B /workspace/afl-build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=afl-clang-fast -DCMAKE_CXX_COMPILER=afl-clang-fast++ -DENABLE_TOOLS=ON -DENABLE_WXWIDGETS=OFF -DENABLE_SHARED_LIBS=OFF -DENABLE_STATIC_LIBS=ON
cmake --build /workspace/afl-build --target iccFromCube --parallel 4
afl-fuzz -i /workspace/iccDEV/.github/ci/afl-seeds/cube -o /workspace/afl-cube-output -V 300 -t 30000 -- /workspace/afl-build/Tools/IccFromCube/iccFromCube @@ /tmp/iccFromCube-output.icc
```

The target command after `--` is the actual invocation. Inspect AFL++'s
`crashes/` and `hangs/` directories and replay any finding with the same built
ICC tool and exact arguments. The AFL++ process status alone does not establish
that every input completed or that no findings were saved.

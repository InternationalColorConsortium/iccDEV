file(READ "${PTX}" code)
file(WRITE "${HEADER}" "#pragma once\nstatic constexpr char kPackedGpuPtx[] = R\"iccdev_ptx(${code})iccdev_ptx\";\n")

#!/bin/sh
# Run the calculator rejection and execution cases through the CLI tools.
set -eu

script_dir=$(CDPATH= cd "$(dirname "$0")" && pwd)
if [ -f "$script_dir/../path.sh" ]; then
  . "$script_dir/../path.sh"
fi
cd "$script_dir"
command -v iccFromXml
command -v iccApplyNamedCmm

./checkInvalidProfiles.sh
iccFromXml calcCheckInit.xml calcCheckInit.icc
iccApplyNamedCmm -debugcalc rgbExercise8bit.txt 0 1 calcCheckInit.icc 1
iccFromXml calcExercizeOps.xml calcExercizeOps.icc
iccApplyNamedCmm -debugcalc rgbExercise8bit.txt 0 1 calcExercizeOps.icc 1

#!/bin/bash
# The package of port/setup/ps3pkg.cpp against that of ps3dev's own tools, byte for byte, on a small game folder.
#   docker run --rm -v <checkout>:/repo bt3-ps3 bash /repo/port/tests/ps3pkg/run.sh
set -euo pipefail
ID=UP0001-BT3P00001_00-0000000000000000
W=$(mktemp -d)
g++ -std=c++17 -O2 -Wall -Wextra -DPS3PKG_TOOL /repo/port/setup/ps3pkg.cpp -o $W/ps3pkg
mkdir -p $W/pkg/USRDIR/data/empty $W/more
source /repo/port/ps3/env.sh
make_self_npdrm /repo/port/build/ps3/bt3.elf $W/pkg/USRDIR/EBOOT.BIN $ID > /dev/null
cp /repo/port/ps3/ICON0.PNG $W/pkg/
for n in 0 1 15 16 17 5000000; do head -c $n /dev/urandom > $W/pkg/USRDIR/data/f$n; done
for extra in 0 7 40; do # the program's size is rounded
    head -c $extra /dev/zero >> $W/pkg/USRDIR/EBOOT.BIN
    pkg --contentid $ID $W/pkg/ $W/theirs.pkg > /dev/null
    package_finalize $W/theirs.pkg
    $W/ps3pkg $ID $W/ours.pkg $W/pkg
    cmp $W/theirs.pkg $W/ours.pkg
done
# a second folder with its place gives what one folder with everything gives
mv $W/pkg/USRDIR/data $W/more/
$W/ps3pkg $ID $W/two.pkg $W/pkg $W/more/data=USRDIR/data
cmp $W/theirs.pkg $W/two.pkg
# nothing is left of one that fails
rm $W/ours.pkg
if $W/ps3pkg short $W/ours.pkg $W/pkg 2> /dev/null || [ -n "$(ls $W/ours.pkg* 2> /dev/null)" ]; then echo "FAILED: a bad id was taken"; exit 1; fi
rm -r $W
echo "ps3pkg: OK, the same bytes as ps3dev's tools"

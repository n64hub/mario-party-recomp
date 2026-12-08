set -euo pipefail
git config --global --add safe.directory '*'
bash tools/recompile.sh -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++
build=build/release-linux
mkdir -p $build
cmake -S . -B $build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
    -DPATCHES_C_COMPILER=clang -DPATCHES_LD=ld.lld -DCMAKE_C_COMPILER_LAUNCHER=ccache \
    -DCMAKE_CXX_COMPILER_LAUNCHER=ccache > $build.log 2>&1 || { tail -20 $build.log; exit 1; }
ninja -C $build MarioPartyRecompiled > $build/build.log 2>&1 || { grep -E ' error|FAILED|undefined' $build/build.log | head -20; exit 1; }
stage=out/diag-linux-x64
rm -rf $stage; mkdir -p $stage
cp $build/MarioPartyRecompiled recompcontrollerdb.txt recomplauncher.json LICENSE $stage/
cp -L /usr/local/lib/libSDL2-2.0.so.0 /usr/lib/x86_64-linux-gnu/libatomic.so.1 $stage/
patchelf --set-rpath '$ORIGIN' $stage/MarioPartyRecompiled
cp -r assets $stage/
ls -la $stage

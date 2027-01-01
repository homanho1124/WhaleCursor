# WhaleCursor 2D 4.0
Native Win32 x64 C++17 application. Build with Zig 0.15.2:
```sh
mkdir -p build
cd src
zig rc /fo ../build/assets.res assets.rc
cd ..
zig c++ -target x86_64-windows-gnu -std=c++17 -O2 -s -municode -Wl,--subsystem,windows src/main.cpp build/assets.res -ldwmapi -lgdi32 -luser32 -lshell32 -lkernel32 -lole32 -luuid -o build/WhaleCursor9D.exe
g++ -O3 -std=c++17 src/test.cpp -o build/test && ./build/test
```
Prepared image assets are embedded in frames.bin. Regenerate from 14 original
transparent sheets with Python 3, Pillow, NumPy, SciPy:
```sh
python src/pack.py art/sheets src/atlas
```
All illustrations are original whale character artwork. Follow and pursuit
algorithms reference Cat Cursor and the MIT Paopao/ChasePaw projects.

# Free Window Resize

A [Windhawk](https://windhawk.net) mod that makes fixed-size windows freely resizable and lifts the minimum/maximum size a program imposes. Works on every program by default; leave programs out with the custom process exclusion list in the mod's **Advanced** tab.

## Install
1. In Windhawk choose **Create a new mod**, replace the template with the contents of `free-resize.wh.cpp`, then **Compile Mod** and **Enable**.
2. To leave a program out: the mod's **Advanced** tab > custom process exclusion list. Anti-cheat protected programs belong in Windhawk's own **Process exclusion list**.

## Test
```powershell
.\tests\run-tests.ps1
```

## Check without installing
```powershell
& "C:\Program Files\Windhawk\Compiler\bin\clang++.exe" --target=x86_64-w64-mingw32 -std=c++23 -DUNICODE -D_UNICODE -DWINVER=0x0A00 -D_WIN32_WINNT=0x0A00 -DWH_MOD -DWH_EDITING -include windhawk_api.h -fsyntax-only -x c++ free-resize.wh.cpp
```
(run from `C:\Program Files\Windhawk\Compiler`).

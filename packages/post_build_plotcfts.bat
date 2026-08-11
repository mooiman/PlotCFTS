echo --- Start: post_build_plotcfts.bat ---

set dest=..\bin\x64\Release
mkdir %dest%
mkdir %dest%\platforms

xcopy /Y "%NETCDF_DIR%\bin\*.dll" "%dest%"
copy %QT6DIR%\bin\Qt6Core.dll %dest%\*.*
copy %QT6DIR%\bin\Qt6Gui.dll %dest%\*.*
copy %QT6DIR%\bin\Qt6PrintSupport.dll %dest%\*.*
copy %QT6DIR%\bin\Qt6Widgets.dll %dest%\*.*
copy "%QT6DIR%\plugins\platforms\qdirect2d.dll" "%dest%\platforms\*.*"
copy "%QT6DIR%\plugins\platforms\qminimal.dll" "%dest%\platforms\*.*"
copy "%QT6DIR%\plugins\platforms\qoffscreen.dll" "%dest%\platforms\*.*"
copy "%QT6DIR%\plugins\platforms\qwindows.dll" "%dest%\platforms\*.*"

echo --- Klaar: post_build_plotcfts.bat---

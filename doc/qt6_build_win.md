```
set OLD_PATH=%PATH%

release x86_64:
set ICU_DIR=D:/sdk/.conan/b/icu5ac3eb01d9be8/p
set PATH=%OLD_PATH%;%ICU_DIR%/bin
cmake -DQT_INTERNAL_CALLED_FROM_CONFIGURE:BOOL=TRUE -DCMAKE_INSTALL_PREFIX=../msvc2026_x86_64_Release -DCMAKE_BUILD_TYPE=Release -DCMAKE_CONFIGURATION_TYPES=Release -DICU_ROOT=%ICU_DIR% -DICU_INCLUDE_DIRS=%ICU_DIR%/include -DFEATURE_icu=ON -G "Ninja Multi-Config" ../src -DBUILD_qtwebengine=OFF -DBUILD_qtwebview=OFF -DFEATURE_sql_ibase=ON -DInterbase_ROOT="D:/programs/fb/3_0"

debug x86_64:
set ICU_DIR=D:/sdk/.conan/b/icu48a02e2f19624/p
set PATH=%OLD_PATH%;%ICU_DIR%/bin
cmake -DQT_INTERNAL_CALLED_FROM_CONFIGURE:BOOL=TRUE -DCMAKE_INSTALL_PREFIX=../msvc2026_x86_64_Debug -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CONFIGURATION_TYPES=Debug -DICU_ROOT=%ICU_DIR% -DICU_INCLUDE_DIRS=%ICU_DIR%/include -DFEATURE_icu=ON -G "Ninja Multi-Config" ../src -DBUILD_qtwebengine=OFF -DBUILD_qtwebview=OFF  -DFEATURE_sql_ibase=ON  -DInterbase_ROOT="D:/programs/fb/3_0" -DBUILD_qtdeclarative=OFF -DBUILD_qtquicktimeline=OFF -DBUILD_qtquick3d=OFF -DBUILD_qtcanvaspainter=OFF -DBUILD_qtgraphs=OFF -DBUILD_qtlocation=OFF -DBUILD_qtquick3dphysics=OFF -DBUILD_qtdoc=OFF -DBUILD_qtlottie=OFF -DBUILD_qtmqtt=OFF -DBUILD_qtopcua=OFF -DBUILD_qtquickeffectmaker=OFF -DBUILD_qtvirtualkeyboard=OFF

cmake --build . --parallel
ninja install
```

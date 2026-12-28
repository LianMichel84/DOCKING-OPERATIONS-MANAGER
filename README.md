# DOCKING OPERATIONS MANAGER (DOM)

MFD genérico para Orbiter 2024 que gestiona los puertos de acoplamiento del vehículo activo.

Estado: **Etapa 2** (MFD mínimo de carga y prueba).

## Dependencias

### Para compilar
- **Orbiter 2024 SDK** (carpeta `Orbitersdk/`): se referencia por ruta, no se copia al repositorio.
  - `include/`: cabeceras. `Orbitersdk.h` incluye las necesarias (OrbiterAPI.h, MFDAPI.h, DrawAPI.h, VesselAPI.h, ModuleAPI.h).
  - `lib/Orbiter.lib` y `lib/Orbitersdk.lib`: librerías de enlazado. Para esta etapa no hacen falta `gcAPI.lib`, `DlgCtrl.lib` ni Lua.
- **Visual Studio 2022** con la carga de trabajo "Desarrollo para escritorio con C++" (compilador MSVC y Windows SDK).
- **CMake 3.15** o superior.

### Para ejecutar
- **Orbiter 2024** instalado.

## Estructura

```
DOM/
├─ CMakeLists.txt
├─ DOM.h
├─ DOM.cpp
├─ README.md
└─ .gitignore
```

## Compilación

Desde PowerShell, en la carpeta del proyecto:

```powershell
cmake -S . -B build -A x64 `
  -DORBITER_SDK="C:/ruta/al/SDK/Orbitersdk" `
  -DORBITER_DIR="C:/ruta/a/Orbiter2024"

cmake --build build --config Release
```

- `ORBITER_SDK`: carpeta que contiene `include/` y `lib/` del SDK.
- `ORBITER_DIR`: carpeta raíz de Orbiter 2024 (la que contiene `Modules/`).
- `-A x64`: obligatorio. Orbiter es de 64 bits y la DLL debe coincidir.

Al terminar, `DOM.dll` se copia a `ORBITER_DIR/Modules/`.

## Instalación y prueba

1. Cerrar Orbiter si está abierto.
2. Compilar como se indica arriba (o copiar `DOM.dll` manualmente a `Orbiter2024/Modules/`).
3. Abrir Orbiter, seleccionar un escenario con un vehículo.
4. Activar el MFD "DOM" con la tecla **D** en un panel con MFD, o desde el menú de MFD.
5. Verificar que aparecen el título "DOCKING OPERATIONS MANAGER" y el nombre del vehículo.

## Notas

- Compilar con Visual Studio en lugar de CMake es posible con un proyecto propio, enlazando `Orbiter.lib` y `Orbitersdk.lib`. Los samples del SDK usan el nombre `OrbiterSDK.lib`; en Windows la diferencia de mayúsculas no afecta.
- No hay archivos de configuración ni nombres de puerto: el MFD usa solo índices.

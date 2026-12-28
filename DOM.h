// DOCKING OPERATIONS MANAGER (DOM) - Etapa 2: MFD minimo de prueba
#pragma once
#include "Orbitersdk.h"

class DomMFD : public MFD2 {
public:
	DomMFD (DWORD w, DWORD h, VESSEL *vessel);
	bool Update (oapi::Sketchpad *skp) override;
};

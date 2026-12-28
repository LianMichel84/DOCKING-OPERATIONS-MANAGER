// DOCKING OPERATIONS MANAGER (DOM) - Etapa 2
#pragma once
#include "Orbitersdk.h"

class DomMFD : public MFD2 {
public:
	DomMFD (DWORD w, DWORD h, VESSEL *vessel);
	bool Update (oapi::Sketchpad *skp) override;
	static OAPI_MSGTYPE DomMsgProc (UINT msg, UINT mfd, WPARAM wparam, LPARAM lparam);
};

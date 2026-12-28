// DOCKING OPERATIONS MANAGER (DOM) - Etapa 3: listado de puertos
#pragma once
#include "Orbitersdk.h"

struct DomPortInfo {
	UINT index;          // indice interno del puerto
	bool docked;
	OBJHANDLE hRemote;   // vehiculo acoplado, o NULL
	int remoteIndex;     // indice del puerto en el vehiculo acoplado, -1 si no se encuentra
	char remoteName[64];
	bool hasIDS;         // el puerto tiene transmisor IDS
	float freq;          // frecuencia IDS [MHz], valida solo si hasIDS
};

class DomMFD : public MFD2 {
public:
	DomMFD (DWORD w, DWORD h, VESSEL *vessel);
	~DomMFD ();
	bool Update (oapi::Sketchpad *skp) override;
	char *ButtonLabel (int bt) override;
	int ButtonMenu (const MFDBUTTONMENU **menu) const override;
	bool ConsumeButton (int bt, int event) override;
	static OAPI_MSGTYPE DomMsgProc (UINT msg, UINT mfd, WPARAM wparam, LPARAM lparam);

private:
	void RefreshPorts ();
	static const int MAX_PORTS = 64;
	DomPortInfo ports[MAX_PORTS];
	int nPorts;
	int selected;     // indice de la fila seleccionada en la lista
	int page;         // pagina actual
	int rowsPerPage;  // filas visibles por pagina
};

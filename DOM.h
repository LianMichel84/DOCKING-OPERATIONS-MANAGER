// DOCKING OPERATIONS MANAGER (DOM) - Etapa 5: IDS CONTROL y desacople
#pragma once
#include "Orbitersdk.h"

enum { SCR_LIST = 0, SCR_IDS = 1 };

struct DomPortInfo {
	UINT index;          // indice de la API (empieza en 0)
	DOCKHANDLE hDock;
	bool docked;
	OBJHANDLE hRemote;
	int remoteIndex;     // indice del puerto en el vehiculo acoplado, -1 si no se encuentra
	char remoteName[64];
	bool hasIDS;         // existe transmisor IDS en el puerto
	bool idsOn;          // el IDS esta encendido
	DWORD ch;            // canal IDS [0..639]
	float freq;          // frecuencia IDS [MHz]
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
	void UpdateList (oapi::Sketchpad *skp);
	void UpdateIDS (oapi::Sketchpad *skp);
	DomPortInfo *FindPort (UINT index);
	int DuplicateOf (DWORD ch);
	void ScanFree (int dir);
	void EnterIDS ();
	void ApplyIDS ();
	void EjectSelected ();

	static const int MAX_PORTS = 64;
	DomPortInfo ports[MAX_PORTS];
	int nPorts;
	int selected;
	int page;
	int rowsPerPage;

	int screen;          // SCR_LIST o SCR_IDS
	UINT editDock;       // indice de la API del puerto que se edita
	DWORD editCh;        // canal provisional
	bool editWasOn;      // estado del IDS al entrar
	char infoMsg[80];    // mensaje informativo o de error
};

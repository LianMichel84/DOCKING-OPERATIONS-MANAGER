// DOCKING OPERATIONS MANAGER (DOM) - Etapa 2: MFD minimo de prueba
#include "DOM.h"
#include <cstdio>
#include <cstring>

static int g_MFDmode = -1;

DomMFD::DomMFD (DWORD w, DWORD h, VESSEL *vessel) : MFD2 (w, h, vessel)
{
}

bool DomMFD::Update (oapi::Sketchpad *skp)
{
	Title (skp, "DOCKING OPERATIONS MANAGER");

	char line[256];
	const char *vname = (pV ? pV->GetName () : nullptr);
	snprintf (line, sizeof (line), "VESSEL: %s", vname ? vname : "(ninguno)");
	skp->Text (10, 40, line, (int)strlen (line));

	const char *estado = "ETAPA 2: carga del MFD";
	skp->Text (10, 60, estado, (int)strlen (estado));
	return true;
}

// Mensaje de registro del modo MFD (patron de los samples del SDK)
static OAPI_MSGTYPE DomMsgProc (UINT msg, UINT mfd, WPARAM wparam, LPARAM lparam)
{
	switch (msg) {
	case OAPI_MSG_MFD_OPENED:
		return (OAPI_MSGTYPE)(new DomMFD (LOWORD (wparam), HIWORD (wparam), (VESSEL *)lparam));
	}
	return 0;
}

DLLCLBK void InitModule (HINSTANCE hDLL)
{
	static char name[] = "DOM";
	MFDMODESPECEX spec;
	spec.name = name;
	spec.key = OAPI_KEY_D;          // tecla de seleccion del modo; revisar que no choque
	spec.context = NULL;
	spec.msgproc = DomMsgProc;
	g_MFDmode = oapiRegisterMFDMode (spec);
}

DLLCLBK void ExitModule (HINSTANCE hDLL)
{
	if (g_MFDmode >= 0) oapiUnregisterMFDMode (g_MFDmode);
}

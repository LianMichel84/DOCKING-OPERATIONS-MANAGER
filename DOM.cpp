// DOCKING OPERATIONS MANAGER (DOM) - Etapa 2: MFD minimo de prueba (diagnostico)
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

static OAPI_MSGTYPE DomMsgProc (UINT msg, UINT mfd, WPARAM wparam, LPARAM lparam)
{
	switch (msg) {
	case OAPI_MSG_MFD_OPENED: {
		char buf[128];
		snprintf (buf, sizeof (buf), "DOM: OAPI_MSG_MFD_OPENED recibido (%u x %u)",
			(unsigned)LOWORD (wparam), (unsigned)HIWORD (wparam));
		oapiWriteLog (buf);
		return (OAPI_MSGTYPE)(new DomMFD (LOWORD (wparam), HIWORD (wparam), (VESSEL *)lparam));
	}
	}
	return 0;
}

DLLCLBK void InitModule (HINSTANCE hDLL)
{
	static char name[] = "DOM";
	MFDMODESPECEX spec;
	spec.name = name;
	spec.key = OAPI_KEY_D;
	spec.context = NULL;
	spec.msgproc = DomMsgProc;
	g_MFDmode = oapiRegisterMFDMode (spec);

	char buf[128];
	snprintf (buf, sizeof (buf), "DOM: oapiRegisterMFDMode devolvio %d", g_MFDmode);
	oapiWriteLog (buf);
}

DLLCLBK void ExitModule (HINSTANCE hDLL)
{
	if (g_MFDmode >= 0) oapiUnregisterMFDMode (g_MFDmode);
}

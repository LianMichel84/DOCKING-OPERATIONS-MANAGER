// DOCKING OPERATIONS MANAGER (DOM) - Etapa 2: MFD minimo de prueba
// Estructura basada en MFDTemplate del SDK
#define _CRT_SECURE_NO_WARNINGS
#define STRICT
#define ORBITER_MODULE
#include "windows.h"
#include "DOM.h"
#include <cstdio>
#include <cstring>
// Version del modulo: Orbiter la usa para reconocer el plugin
DLLCLBK char *ModuleDate () { return (char*)__DATE__; }

static int g_MFDmode = -1;

// Diagnostico: escribe en un archivo con ruta absoluta
static void DomLog (const char *texto)
{
	FILE *f = fopen ("D:\\Programas\\Orbiter-2024\\DOM_debug.txt", "a");
	if (f) {
		fprintf (f, "%s\n", texto);
		fclose (f);
	}
}

// ==============================================================
// API interface

DLLCLBK void InitModule (HINSTANCE hDLL)
{
	DomLog ("DOM: InitModule ejecutado");

	static char name[] = "DOM";
	MFDMODESPECEX spec;
	spec.name = name;
	spec.key = OAPI_KEY_D;
	spec.context = NULL;
	spec.msgproc = DomMsgProc;
	g_MFDmode = oapiRegisterMFDMode (spec);

	char buf[128];
	snprintf (buf, sizeof (buf), "DOM: oapiRegisterMFDMode devolvio %d", g_MFDmode);
	DomLog (buf);
}

DLLCLBK void ExitModule (HINSTANCE hDLL)
{
	DomLog ("DOM: ExitModule ejecutado");
	if (g_MFDmode >= 0) oapiUnregisterMFDMode (g_MFDmode);
}

// ==============================================================
// MFD class implementation

DomMFD::DomMFD (DWORD w, DWORD h, VESSEL *vessel) : MFD2 (w, h, vessel)
{
	DomLog ("DOM: constructor de DomMFD ejecutado");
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

// MFD message parser
OAPI_MSGTYPE DomMFD::DomMsgProc (UINT msg, UINT mfd, WPARAM wparam, LPARAM lparam)
{
	char buf[160];
	snprintf (buf, sizeof (buf), "DOM: DomMsgProc recibio msg=%u", (unsigned)msg);
	DomLog (buf);

	switch (msg) {
	case OAPI_MSG_MFD_OPENED:
		return (OAPI_MSGTYPE)(new DomMFD (LOWORD (wparam), HIWORD (wparam), (VESSEL *)lparam));
	}
	return 0;
}

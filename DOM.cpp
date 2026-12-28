// DOCKING OPERATIONS MANAGER (DOM) - Etapa 2: MFD minimo de prueba
#define _CRT_SECURE_NO_WARNINGS
#define STRICT
#define ORBITER_MODULE
#include "windows.h"
#include "DOM.h"
#include <cstdio>
#include <cstring>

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
	spec.msgproc = DomMFD::DomMsgProc;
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

DomMFD::~DomMFD ()
{
}

// Etiquetas de los botones: maximo 3 caracteres
char *DomMFD::ButtonLabel (int bt)
{
	static char l0[] = "UP";
	static char l1[] = "DN";
	static char l2[] = "NXT";
	static char l3[] = "PRV";
	static char *label[4] = { l0, l1, l2, l3 };
	return (bt >= 0 && bt < 4) ? label[bt] : NULL;
}

// Descripciones de los botones, mostradas por Orbiter
int DomMFD::ButtonMenu (const MFDBUTTONMENU **menu) const
{
	static const MFDBUTTONMENU mnu[4] = {
		{ "Fila anterior",    0, 0 },
		{ "Fila siguiente",   0, 0 },
		{ "Pagina siguiente", 0, 0 },
		{ "Pagina anterior",  0, 0 }
	};
	if (menu) *menu = mnu;
	return 4;
}

bool DomMFD::ConsumeButton (int bt, int event)
{
	if (!(event & PANEL_MOUSE_LBDOWN)) return false;

	switch (bt) {
	case 0: // UP: fila anterior
		if (selected > 0) selected--;
		return true;
	case 1: // DN: fila siguiente
		if (selected < nPorts - 1) selected++;
		return true;
	case 2: { // NXT: primera fila de la pagina siguiente
		int next = (page + 1) * rowsPerPage;
		if (next < nPorts) selected = next;
		return true;
	}
	case 3: { // PRV: primera fila de la pagina anterior
		if (page > 0) selected = (page - 1) * rowsPerPage;
		return true;
	}
	}
	return false;
}

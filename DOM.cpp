// DOCKING OPERATIONS MANAGER (DOM) - Etapa 3: listado de puertos
#define _CRT_SECURE_NO_WARNINGS
#define STRICT
#define ORBITER_MODULE
#include "windows.h"
#include "DOM.h"
#include <cstdio>
#include <cstring>

static int g_MFDmode = -1;

// ==============================================================
// API interface

DLLCLBK void InitModule (HINSTANCE hDLL)
{
	static char name[] = "DOM";
	MFDMODESPECEX spec;
	spec.name = name;
	spec.key = OAPI_KEY_D;
	spec.context = NULL;
	spec.msgproc = DomMFD::DomMsgProc;
	g_MFDmode = oapiRegisterMFDMode (spec);
}

DLLCLBK void ExitModule (HINSTANCE hDLL)
{
	if (g_MFDmode >= 0) oapiUnregisterMFDMode (g_MFDmode);
}

// ==============================================================
// MFD class implementation

DomMFD::DomMFD (DWORD w, DWORD h, VESSEL *vessel)
	: MFD2 (w, h, vessel), nPorts (0), selected (0), page (0), rowsPerPage (10)
{
}

DomMFD::~DomMFD ()
{
}

// Lee los puertos del vehiculo activo y su estado actual
void DomMFD::RefreshPorts ()
{
	nPorts = 0;
	if (!pV) return;

	UINT n = pV->DockCount ();
	for (UINT i = 0; i < n && nPorts < MAX_PORTS; i++) {
		DOCKHANDLE h = pV->GetDockHandle (i);
		if (!h) continue;

		DomPortInfo &p = ports[nPorts];
		p.index = i;
		p.docked = false;
		p.hRemote = NULL;
		p.remoteIndex = -1;
		p.remoteName[0] = '\0';

		OBJHANDLE hr = pV->GetDockStatus (h);
		if (hr) {
			p.docked = true;
			p.hRemote = hr;
			VESSEL *rv = oapiGetVesselInterface (hr);
			if (rv) {
				snprintf (p.remoteName, sizeof (p.remoteName), "%s", rv->GetName ());
				// Buscar en el vehiculo remoto el puerto que apunta a este vehiculo
				UINT m = rv->DockCount ();
				for (UINT j = 0; j < m; j++) {
					DOCKHANDLE rh = rv->GetDockHandle (j);
					if (rh && rv->GetDockStatus (rh) == pV->GetHandle ()) {
						p.remoteIndex = (int)j;
						break;
					}
				}
			}
		}

		NAVHANDLE nh = pV->GetIDS (h);
		p.hasIDS = (nh != NULL);
		p.freq = p.hasIDS ? oapiGetNavFreq (nh) : 0.0f;

		nPorts++;
	}
}

bool DomMFD::Update (oapi::Sketchpad *skp)
{
	Title (skp, "DOCKING OPERATIONS MANAGER");

	char buf[160];
	const char *vname = (pV ? pV->GetName () : NULL);
	snprintf (buf, sizeof (buf), "%s", vname ? vname : "(ninguno)");
	skp->Text (10, 26, buf, (int)strlen (buf));

	RefreshPorts ();

	const int headerY = 44;
	const int firstRowY = 60;
	const int rowH = 14;

	rowsPerPage = (int)(H - firstRowY - 20) / rowH;
	if (rowsPerPage < 1) rowsPerPage = 1;

	if (selected >= nPorts) selected = nPorts - 1;
	if (selected < 0) selected = 0;
	page = selected / rowsPerPage;

	// Cabecera de columnas
	skp->Text (14, headerY, "PORT", 4);
	skp->Text (50, headerY, "STATUS", 6);
	skp->Text (120, headerY, "VESSEL / PORT", 13);
	skp->Text ((int)W - 40, headerY, "IDS", 3);

	// Filas de la pagina actual
	int first = page * rowsPerPage;
	int last = first + rowsPerPage;
	if (last > nPorts) last = nPorts;

	for (int i = first; i < last; i++) {
		const DomPortInfo &p = ports[i];
		int y = firstRowY + (i - first) * rowH;

		if (i == selected) skp->Text (2, y, ">", 1);

		snprintf (buf, sizeof (buf), "%u", p.index);
		skp->Text (14, y, buf, (int)strlen (buf));

		const char *st = p.docked ? "DOCKED" : "FREE";
		skp->Text (50, y, st, (int)strlen (st));

		if (p.docked) {
			if (p.remoteIndex >= 0)
				snprintf (buf, sizeof (buf), "%s / %d", p.remoteName, p.remoteIndex);
			else
				snprintf (buf, sizeof (buf), "%s / ?", p.remoteName);
		} else {
			snprintf (buf, sizeof (buf), "--");
		}
		skp->Text (120, y, buf, (int)strlen (buf));

		if (p.hasIDS) snprintf (buf, sizeof (buf), "%.2f", p.freq);
		else          snprintf (buf, sizeof (buf), "...");
		skp->Text ((int)W - 40, y, buf, (int)strlen (buf));
	}

	if (nPorts == 0) {
		const char *sin = "SIN PUERTOS";
		skp->Text (14, firstRowY, sin, (int)strlen (sin));
	}

	// Pie: pagina actual y total
	int pages = (nPorts > 0) ? (nPorts + rowsPerPage - 1) / rowsPerPage : 1;
	snprintf (buf, sizeof (buf), "PAG %d/%d", page + 1, pages);
	skp->Text (10, (int)H - 14, buf, (int)strlen (buf));

	return true;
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

OAPI_MSGTYPE DomMFD::DomMsgProc (UINT msg, UINT mfd, WPARAM wparam, LPARAM lparam)
{
	switch (msg) {
	case OAPI_MSG_MFD_OPENED:
		return (OAPI_MSGTYPE)(new DomMFD (LOWORD (wparam), HIWORD (wparam), (VESSEL *)lparam));
	}
	return 0;
}

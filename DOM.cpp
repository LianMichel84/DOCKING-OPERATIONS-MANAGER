// DOCKING OPERATIONS MANAGER (DOM) - Etapa 3: listado de puertos
#define _CRT_SECURE_NO_WARNINGS
#define STRICT
#define ORBITER_MODULE
#include "windows.h"
#include "DOM.h"
#include <cstdio>
#include <cstring>

static int g_MFDmode = -1;

// Colores (formato COLORREF: 0x00BBGGRR)
static const DWORD COL_HEADER = 0x00FFFF; // amarillo: cabeceras de columna
static const DWORD COL_TEXT   = 0xFFFFFF; // blanco: datos
static const DWORD COL_FREE   = 0x00FF00; // verde: puerto libre
static const DWORD COL_DOCKED = 0x0080FF; // naranja: puerto acoplado

// Posiciones de columna (pixeles)
static const int X_PORT   = 8;
static const int X_STATUS = 48;
static const int X_VESSEL = 118;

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
	// Titulo: color por defecto de Orbiter
	Title (skp, "DOCKING OPERATIONS MANAGER");

	char buf[160];
	const char *vname = (pV ? pV->GetName () : NULL);
	snprintf (buf, sizeof (buf), "%s", vname ? vname : "(ninguno)");
	skp->SetTextAlign (oapi::Sketchpad::LEFT, oapi::Sketchpad::TOP);
	skp->SetTextColor (COL_TEXT);
	skp->Text (X_PORT, 24, buf, (int)strlen (buf));

	RefreshPorts ();

	const int headerY = 44;
	const int firstRowY = 64;
	const int rowH = 18;

	rowsPerPage = (int)(H - firstRowY - 22) / rowH;
	if (rowsPerPage < 1) rowsPerPage = 1;

	if (selected >= nPorts) selected = nPorts - 1;
	if (selected < 0) selected = 0;
	page = selected / rowsPerPage;

	// Cabecera de columnas
	skp->SetTextColor (COL_HEADER);
	skp->SetTextAlign (oapi::Sketchpad::LEFT, oapi::Sketchpad::TOP);
	skp->Text (X_PORT,   headerY, "PORT", 4);
	skp->Text (X_STATUS, headerY, "STATUS", 6);
	skp->Text (X_VESSEL, headerY, "VESSEL / PORT", 13);
	skp->SetTextAlign (oapi::Sketchpad::RIGHT, oapi::Sketchpad::TOP);
	skp->Text ((int)W - 8, headerY, "IDS", 3);

	// Filas de la pagina actual
	int first = page * rowsPerPage;
	int last = first + rowsPerPage;
	if (last > nPorts) last = nPorts;

	for (int i = first; i < last; i++) {
		const DomPortInfo &p = ports[i];
		int y = firstRowY + (i - first) * rowH;

		skp->SetTextAlign (oapi::Sketchpad::LEFT, oapi::Sketchpad::TOP);

		// Indicador de fila seleccionada
		skp->SetTextColor (COL_HEADER);
		if (i == selected) skp->Text (2, y, ">", 1);

		// Indice del puerto
		skp->SetTextColor (COL_TEXT);
		snprintf (buf, sizeof (buf), "%u", p.index);
		skp->Text (X_PORT, y, buf, (int)strlen (buf));

		// Estado: "free" en verde, "DOCKED" en naranja
		if (p.docked) {
			skp->SetTextColor (COL_DOCKED);
			skp->Text (X_STATUS, y, "DOCKED", 6);
		} else {
			skp->SetTextColor (COL_FREE);
			skp->Text (X_STATUS, y, "free", 4);
		}

		// Vehiculo y puerto remoto (nombre acortado a 8 caracteres)
		skp->SetTextColor (COL_TEXT);
		if (p.docked) {
			if (p.remoteIndex >= 0)
				snprintf (buf, sizeof (buf), "%.8s / %d", p.remoteName, p.remoteIndex);
			else
				snprintf (buf, sizeof (buf), "%.8s / ?", p.remoteName);
		} else {
			snprintf (buf, sizeof (buf), "--");
		}
		skp->Text (X_VESSEL, y, buf, (int)strlen (buf));

		// Frecuencia IDS, alineada a la derecha para que no se corte
		if (p.hasIDS) snprintf (buf, sizeof (buf), "%.2f", p.freq);
		else          snprintf (buf, sizeof (buf), "...");
		skp->SetTextAlign (oapi::Sketchpad::RIGHT, oapi::Sketchpad::TOP);
		skp->Text ((int)W - 8, y, buf, (int)strlen (buf));
	}

	skp->SetTextAlign (oapi::Sketchpad::LEFT, oapi::Sketchpad::TOP);

	if (nPorts == 0) {
		skp->SetTextColor (COL_TEXT);
		const char *sin = "SIN PUERTOS";
		skp->Text (X_PORT, firstRowY, sin, (int)strlen (sin));
	}

	// Pie: pagina actual y total
	int pages = (nPorts > 0) ? (nPorts + rowsPerPage - 1) / rowsPerPage : 1;
	snprintf (buf, sizeof (buf), "PAG %d/%d", page + 1, pages);
	skp->SetTextColor (COL_HEADER);
	skp->Text (X_PORT, (int)H - 14, buf, (int)strlen (buf));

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

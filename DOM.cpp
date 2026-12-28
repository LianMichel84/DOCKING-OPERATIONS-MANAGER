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

		// Frecuencia IDS, alineada a

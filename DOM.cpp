// DOCKING OPERATIONS MANAGER (DOM) - Etapa 5: IDS CONTROL
#define _CRT_SECURE_NO_WARNINGS
#define STRICT
#define ORBITER_MODULE
#include "windows.h"
#include "DOM.h"
#include <cstdio>
#include <cstring>

static int g_MFDmode = -1;

// Colores (formato COLORREF: 0x00BBGGRR)
static const DWORD COL_HEADER = 0x00FFFF; // amarillo
static const DWORD COL_TEXT   = 0xFFFFFF; // blanco
static const DWORD COL_FREE   = 0x00FF00; // verde
static const DWORD COL_DOCKED = 0x0080FF; // naranja
static const DWORD COL_ERROR  = 0x0000FF; // rojo

// Posiciones de columna (pixeles)
static const int X_PORT   = 8;
static const int X_STATUS = 80;
static const int X_VESSEL = 160;

// Canales IDS: frecuencia = 108.00 + 0.05 * canal
static const int CH_MIN = 0;
static const int CH_MAX = 639;
static const int CH_PER_MHZ = 20;

static float ChToFreq (DWORD ch)
{
	return 108.0f + 0.05f * (float)ch;
}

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
	: MFD2 (w, h, vessel), nPorts (0), selected (0), page (0), rowsPerPage (10),
	  screen (SCR_LIST), editDock (0), editCh (0), editWasOn (false)
{
	infoMsg[0] = '\0';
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
		p.hDock = h;
		p.docked = false;
		p.hRemote = NULL;
		p.remoteIndex = -1;
		p.remoteName[0] = '\0';
		p.hasIDS = false;
		p.idsOn = false;
		p.ch = 0;
		p.freq = 0.0f;

		OBJHANDLE hr = pV->GetDockStatus (h);
		if (hr) {
			p.docked = true;
			p.hRemote = hr;
			VESSEL *rv = oapiGetVesselInterface (hr);
			if (rv) {
				snprintf (p.remoteName, sizeof (p.remoteName), "%s", rv->GetName ());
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
		if (nh) {
			p.hasIDS = true;
			p.ch = oapiGetNavChannel (nh);
			p.freq = oapiGetNavFreq (nh);
			// Sin cambiar el canal: devuelve true solo si el IDS esta encendido
			p.idsOn = pV->SetIDSChannel (h, p.ch);
		}

		nPorts++;
	}
}

DomPortInfo *DomMFD::FindPort (UINT index)
{
	for (int i = 0; i < nPorts; i++) {
		if (ports[i].index == index) return &ports[i];
	}
	return NULL;
}

// Devuelve el indice de otro puerto con el IDS encendido en ese canal, o -1
int DomMFD::DuplicateOf (DWORD ch)
{
	for (int i = 0; i < nPorts; i++) {
		if (ports[i].idsOn && ports[i].index != editDock && ports[i].ch == ch)
			return (int)ports[i].index;
	}
	return -1;
}

// SC-/SC+: busca el siguiente canal libre en la direccion indicada
void DomMFD::ScanFree (int dir)
{
	int c = (int)editCh + dir;
	while (c >= CH_MIN && c <= CH_MAX) {
		if (DuplicateOf ((DWORD)c) < 0) {
			editCh = (DWORD)c;
			infoMsg[0] = '\0';
			return;
		}
		c += dir;
	}
	snprintf (infoMsg, sizeof (infoMsg), "NO HAY FRECUENCIA LIBRE");
}

// Entra en IDS CONTROL para el puerto seleccionado
void DomMFD::EnterIDS ()
{
	if (selected < 0 || selected >= nPorts) return;
	DomPortInfo &p = ports[selected];
	if (!p.hasIDS) {
		snprintf (infoMsg, sizeof (infoMsg), "PORT %u: SIN IDS", p.index);
		return;
	}
	editDock = p.index;
	editWasOn = p.idsOn;
	editCh = p.idsOn ? p.ch : 0; // IDS apagado: partida en 108.00 MHz
	infoMsg[0] = '\0';
	screen = SCR_IDS;
}

// RTN: aplica el canal provisional, o no lo hace si esta duplicado
void DomMFD::ApplyIDS ()
{
	DOCKHANDLE h = pV ? pV->GetDockHandle (editDock) : NULL;
	if (!h) {
		screen = SCR_LIST;
		return;
	}

	if (DuplicateOf (editCh) >= 0) {
		snprintf (infoMsg, sizeof (infoMsg), "WARNING: DUPLICATE IDS FREQUENCY");
		return;
	}

	if (!editWasOn) pV->EnableIDS (h, true);

	if (!pV->SetIDSChannel (h, editCh)) {
		if (!editWasOn) pV->EnableIDS (h, false);
		snprintf (infoMsg, sizeof (infoMsg), "PORT %u: IDS NO APLICADO", editDock);
		return;
	}

	snprintf (infoMsg, sizeof (infoMsg), "PORT %u: IDS FREQUENCY UPDATED", editDock);
	screen = SCR_LIST;
}

bool DomMFD::Update (oapi::Sketchpad *skp)
{
	Title (skp, "DOCKING OPERATIONS MANAGER");

	RefreshPorts ();

	if (screen == SCR_IDS && (!pV || !pV->GetDockHandle (editDock))) {
		screen = SCR_LIST;
	}

	if (screen == SCR_IDS) UpdateIDS (skp);
	else                   UpdateList (skp);
	return true;
}

void DomMFD::UpdateList (oapi::Sketchpad *skp)
{
	char buf[160];
	const char *vname = (pV ? pV->GetName () : NULL);
	snprintf (buf, sizeof (buf), "%s", vname ? vname : "(ninguno)");
	skp->SetTextAlign (oapi::Sketchpad::LEFT, oapi::Sketchpad::TOP);
	skp->SetTextColor (COL_TEXT);
	skp->Text (X_PORT, 24, buf, (int)strlen (buf));

	const int headerY = 44;
	const int firstRowY = 64;
	const int rowH = 18;

	rowsPerPage = (int)(H - firstRowY - 30) / rowH;
	if (rowsPerPage < 1) rowsPerPage = 1;

	if (selected >= nPorts) selected = nPorts - 1;
	if (selected < 0) selected = 0;
	page = selected / rowsPerPage;

	skp->SetTextColor (COL_HEADER);
	skp->SetTextAlign (oapi::Sketchpad::LEFT, oapi::Sketchpad::TOP);
	skp->Text (X_PORT,   headerY, "PORT", 4);
	skp->Text (X_STATUS, headerY, "STATUS", 6);
	skp->Text (X_VESSEL, headerY, "VESSEL / PORT", 13);
	skp->SetTextAlign (oapi::Sketchpad::RIGHT, oapi::Sketchpad::TOP);
	skp->Text ((int)W - 8, headerY, "IDS", 3);

	int first = page * rowsPerPage;
	int last = first + rowsPerPage;
	if (last > nPorts) last = nPorts;

	for (int i = first; i < last; i++) {
		const DomPortInfo &p = ports[i];
		int y = firstRowY + (i - first) * rowH;

		skp->SetTextAlign (oapi::Sketchpad::LEFT, oapi::Sketchpad::TOP);

		skp->SetTextColor (COL_HEADER);
		if (i == selected) skp->Text (2, y, ">", 1);

		skp->SetTextColor (COL_TEXT);
		snprintf (buf, sizeof (buf), "%u", p.index);
		skp->Text (X_PORT, y, buf, (int)strlen (buf));

		if (p.docked) {
			skp->SetTextColor (COL_DOCKED);
			skp->Text (X_STATUS, y, "DOCKED", 6);
		} else {
			skp->SetTextColor (COL_FREE);
			skp->Text (X_STATUS, y, "free", 4);
		}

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

		if (p.idsOn) snprintf (buf, sizeof (buf), "%.2f", p.freq);
		else         snprintf (buf, sizeof (buf), "...");
		skp->SetTextAlign (oapi::Sketchpad::RIGHT, oapi::Sketchpad::TOP);
		skp->Text ((int)W - 8, y, buf, (int)strlen (buf));
	}

	skp->SetTextAlign (oapi::Sketchpad::LEFT, oapi::Sketchpad::TOP);

	if (nPorts == 0) {
		skp->SetTextColor (COL_TEXT);
		const char *sin = "SIN PUERTOS";
		skp->Text (X_PORT, firstRowY, sin, (int)strlen (sin));
	}

	if (infoMsg[0]) {
		skp->SetTextColor (COL_ERROR);
		skp->Text (X_PORT, (int)H - 30, infoMsg, (int)strlen (infoMsg));
	}

	int pages = (nPorts > 0) ? (nPorts + rowsPerPage - 1) / rowsPerPage : 1;
	snprintf (buf, sizeof (buf), "PAG %d/%d", page + 1, pages);
	skp->SetTextColor (COL_HEADER);
	skp->Text (X_PORT, (int)H - 14, buf, (int)strlen (buf));
}

void DomMFD::UpdateIDS (oapi::Sketchpad *skp)
{
	char buf[160];
	skp->SetTextAlign (oapi::Sketchpad::LEFT, oapi::Sketchpad::TOP);

	skp->SetTextColor (COL_HEADER);
	snprintf (buf, sizeof (buf), "IDS CONTROL - PORT %u", editDock);
	skp->Text (X_PORT, 26, buf, (int)strlen (buf));

	skp->SetTextColor (COL_FREE);
	snprintf (buf, sizeof (buf), "%.2f MHz", ChToFreq (editCh));
	skp->Text (X_PORT, 52, buf, (int)strlen (buf));

	skp->SetTextColor (COL_TEXT);
	snprintf (buf, sizeof (buf), "CH %u", (unsigned)editCh);
	skp->Text (X_PORT, 76, buf, (int)strlen (buf));

	snprintf (buf, sizeof (buf), "IDS ORIGINAL: %s", editWasOn ? "ON" : "OFF");
	skp->Text (X_PORT, 94, buf, (int)strlen (buf));

	const char *ayuda = "RTN aplica, ESC descarta";
	skp->Text (X_PORT, 112, ayuda, (int)strlen (ayuda));

	int dup = DuplicateOf (editCh);
	if (dup >= 0) {
		skp->SetTextColor (COL_ERROR);
		snprintf (buf, sizeof (buf), "DUPLICADA CON PORT %d", dup);
		skp->Text (X_PORT, 136, buf, (int)strlen (buf));
	}

	if (infoMsg[0]) {
		skp->SetTextColor (COL_ERROR);
		skp->Text (X_PORT, (int)H - 30, infoMsg, (int)strlen (infoMsg));
	}
}

// Etiquetas de los botones: maximo 3 caracteres
char *DomMFD::ButtonLabel (int bt)
{
	static char l0[] = "UP";
	static char l1[] = "DN";
	static char l2[] = "NXT";
	static char l3[] = "PRV";
	static char l4[] = "IDS";
	static char *listLabel[5] = { l0, l1, l2, l3, l4 };

	static char i0[] = "<";
	static char i1[] = ">";
	static char i2[] = "<<";
	static char i3[] = ">>";
	static char i4[] = "SC-";
	static char i5[] = "SC+";
	static char i6[] = "RTN";
	static char i7[] = "ESC";
	static char *idsLabel[8] = { i0, i1, i2, i3, i4, i5, i6, i7 };

	if (screen == SCR_IDS)
		return (bt >= 0 && bt < 8) ? idsLabel[bt] : NULL;
	return (bt >= 0 && bt < 5) ? listLabel[bt] : NULL;
}

// Descripciones de los botones, mostradas por Orbiter
int DomMFD::ButtonMenu (const MFDBUTTONMENU **menu) const
{
	static const MFDBUTTONMENU mnuList[5] = {
		{ "Fila anterior",    0, 0 },
		{ "Fila siguiente",   0, 0 },
		{ "Pagina siguiente", 0, 0 },
		{ "Pagina anterior",  0, 0 },
		{ "Control IDS",      0, 0 }
	};
	static const MFDBUTTONMENU mnuIDS[8] = {
		{ "Canal -1 MHz",          0, 0 },
		{ "Canal +1 MHz",          0, 0 },
		{ "Paso -0.05 MHz",        0, 0 },
		{ "Paso +0.05 MHz",        0, 0 },
		{ "Buscar libre abajo",    0, 0 },
		{ "Buscar libre arriba",   0, 0 },
		{ "Aplicar y volver",      0, 0 },
		{ "Descartar y volver",    0, 0 }
	};

	if (screen == SCR_IDS) {
		if (menu) *menu = mnuIDS;
		return 8;
	}
	if (menu) *menu = mnuList;
	return 5;
}

bool DomMFD::ConsumeButton (int bt, int event)
{
	if (!(event & PANEL_MOUSE_LBDOWN)) return false;

	if (screen == SCR_IDS) {
		switch (bt) {
		case 0: { // <: -1 MHz
			int c = (int)editCh - CH_PER_MHZ;
			editCh = (DWORD)(c < CH_MIN ? CH_MIN : c);
			return true;
		}
		case 1: { // >: +1 MHz
			int c = (int)editCh + CH_PER_MHZ;
			editCh = (DWORD)(c > CH_MAX ? CH_MAX : c);
			return true;
		}
		case 2: // <<: -0.05 MHz
			if ((int)editCh > CH_MIN) editCh--;
			return true;
		case 3: // >>: +0.05 MHz
			if ((int)editCh < CH_MAX) editCh++;
			return true;
		case 4: // SC-
			ScanFree (-1);
			return true;
		case 5: // SC+
			ScanFree (+1);
			return true;
		case 6: // RTN
			ApplyIDS ();
			return true;
		case 7: // ESC: descarta los cambios provisionales
			infoMsg[0] = '\0';
			screen = SCR_LIST;
			return true;
		}
		return false;
	}

	switch (bt) {
	case 0: // UP
		if (selected > 0) selected--;
		return true;
	case 1: // DN
		if (selected < nPorts - 1) selected++;
		return true;
	case 2: { // NXT
		int next = (page + 1) * rowsPerPage;
		if (next < nPorts) selected = next;
		return true;
	}
	case 3: { // PRV
		if (page > 0) selected = (page - 1) * rowsPerPage;
		return true;
	}
	case 4: // IDS
		EnterIDS ();
		return true;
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

// DOCKING OPERATIONS MANAGER (DOM) - Etapa 5: IDS CONTROL y desacople
#define _CRT_SECURE_NO_WARNINGS
#define STRICT
#define ORBITER_MODULE
#include "windows.h"
#include "DOM.h"
#include <cstdio>
#include <cstring>

static int g_MFDmode = -1;

// Colores (formato COLORREF: 0x00BBGGRR)
static const DWORD COL_HEADER = 0x00FFFF; // amarillo: cabeceras y separador
static const DWORD COL_TEXT   = 0xFFFFFF; // blanco: nombre de vehiculo y datos
static const DWORD COL_ACTIVE = 0x00FF00; // verde: free y frecuencia
static const DWORD COL_DOCKED = 0x0080FF; // naranja: DOCKED
static const DWORD COL_ERROR  = 0x0000FF; // rojo: avisos

// Separacion de columnas: ancho aproximado de un caracter en pixeles.
// Si las columnas se pisan, sube este valor. Si estan demasiado separadas, bajalo.
static const int CHAR_W = 10;
static const int X_MARGIN = 8;
static const int X_PORT   = X_MARGIN;
static const int X_STATUS = X_MARGIN + 8 * CHAR_W;
static const int X_VESSEL = X_MARGIN + 17 * CHAR_W;

// Alturas del pie: numero de pagina y aviso, ambos por encima del borde inferior
static const int Y_PAGE = -34; // desde el borde inferior
static const int Y_MSG  = -54; // desde el borde inferior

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

// Entra en IDS CONTROL para el puerto seleccionado (tenga o no IDS)
void DomMFD::EnterIDS ()
{
	if (selected < 0 || selected >= nPorts) return;
	DomPortInfo &p = ports[selected];
	editDock = p.index;
	editWasOn = p.idsOn;
	// IDS apagado o inexistente: partida en la frecuencia mas baja (108.00 MHz)
	editCh = p.idsOn ? p.ch : (DWORD)CH_MIN;
	infoMsg[0] = '\0';
	screen = SCR_IDS;
	InvalidateButtons ();
}

// RTN: enciende el IDS con la frecuencia elegida, salvo que este duplicada
void DomMFD::ApplyIDS ()
{
	DOCKHANDLE h = pV ? pV->GetDockHandle (editDock) : NULL;
	if (!h) {
		screen = SCR_LIST;
		InvalidateButtons ();
		return;
	}

	int dup = DuplicateOf (editCh);
	if (dup >= 0) {
		snprintf (infoMsg, sizeof (infoMsg), "WARNING: DUPLICATE IDS FREQUENCY - PORT %d", dup);
		return; // permanece en IDS CONTROL
	}

	if (!editWasOn) pV->EnableIDS (h, true);

	if (!pV->SetIDSChannel (h, editCh)) {
		if (!editWasOn) pV->EnableIDS (h, false);
		snprintf (infoMsg, sizeof (infoMsg), "PORT %u: IDS NO DISPONIBLE", editDock);
		return; // permanece en IDS CONTROL
	}

	infoMsg[0] = '\0';
	screen = SCR_LIST;
	InvalidateButtons ();
}

// EJT: desacopla el puerto seleccionado usando su indice de la API
void DomMFD::EjectSelected ()
{
	if (selected < 0 || selected >= nPorts) return;
	DomPortInfo &p = ports[selected];
	UINT idx = p.index;

	if (!p.docked) {
		snprintf (infoMsg, sizeof (infoMsg), "PORT %u: LIBRE", idx);
		return;
	}

	if (pV && pV->Undock (idx))
		snprintf (infoMsg, sizeof (infoMsg), "PORT %u: VESSEL UNDOCKED", idx);
	else
		snprintf (infoMsg, sizeof (infoMsg), "PORT %u: NO SE PUDO DESACOPLAR", idx);
}

bool DomMFD::Update (oapi::Sketchpad *skp)
{
	Title (skp, "DOCKING OPERATIONS MANAGER");

	RefreshPorts ();

	if (screen == SCR_IDS && (!pV || !pV->GetDockHandle (editDock))) {
		screen = SCR_LIST;
		InvalidateButtons ();
	}

	if (screen == SCR_IDS) UpdateIDS (skp);
	else                   UpdateList (skp);
	return true;
}

void DomMFD::UpdateList (oapi::Sketchpad *skp)
{
	char buf[160];
	skp->SetTextAlign (oapi::Sketchpad::LEFT, oapi::Sketchpad::TOP);

	// Nombre del vehiculo activo
	const char *vname = (pV ? pV->GetName () : NULL);
	snprintf (buf, sizeof (buf), "%s", vname ? vname : "(ninguno)");
	skp->SetTextColor (COL_TEXT);
	skp->Text (X_PORT, 26, buf, (int)strlen (buf));

	const int headerY = 46;
	const int lineY = 62;
	const int firstRowY = 80;
	const int rowH = 20;

	// Dejar margen inferior para el aviso y el numero de pagina
	rowsPerPage = (int)(H - firstRowY - 60) / rowH;
	if (rowsPerPage < 1) rowsPerPage = 1;

	if (selected >= nPorts) selected = nPorts - 1;
	if (selected < 0) selected = 0;
	page = selected / rowsPerPage;

	// Cabeceras
	skp->SetTextColor (COL_HEADER);
	skp->Text (X_PORT,   headerY, "PORT", 4);
	skp->Text (X_STATUS, headerY, "STATUS", 6);
	skp->Text (X_VESSEL, headerY, "VESSEL/PORT", 11);
	skp->SetTextAlign (oapi::Sketchpad::RIGHT, oapi::Sketchpad::TOP);
	skp->Text ((int)W - X_MARGIN, headerY, "IDS", 3);

	// Linea separadora de guiones amarillos
	skp->SetTextAlign (oapi::Sketchpad::LEFT, oapi::Sketchpad::TOP);
	int nDash = ((int)W - 2 * X_MARGIN) / CHAR_W;
	if (nDash > 120) nDash = 120;
	char dashes[128];
	for (int k = 0; k < nDash; k++) dashes[k] = '-';
	dashes[nDash] = '\0';
	skp->Text (X_PORT, lineY, dashes, nDash);

	// Filas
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

		// Numero consecutivo a partir de 1 (solo visual)
		skp->SetTextColor (COL_TEXT);
		snprintf (buf, sizeof (buf), "%d", i + 1);
		skp->Text (X_PORT, y, buf, (int)strlen (buf));

		// Estado: DOCKED en naranja, free en verde
		if (p.docked) {
			skp->SetTextColor (COL_DOCKED);
			skp->Text (X_STATUS, y, "DOCKED", 6);
		} else {
			skp->SetTextColor (COL_ACTIVE);
			skp->Text (X_STATUS, y, "free", 4);
		}

		// Vehiculo y puerto remoto: indice de la API del remoto + 1
		skp->SetTextColor (COL_TEXT);
		if (p.docked) {
			if (p.remoteIndex >= 0)
				snprintf (buf, sizeof (buf), "%.8s/%2d", p.remoteName, p.remoteIndex + 1);
			else
				snprintf (buf, sizeof (buf), "%.8s/ ?", p.remoteName);
		} else {
			snprintf (buf, sizeof (buf), "---");
		}
		skp->Text (X_VESSEL, y, buf, (int)strlen (buf));

		// Frecuencia IDS, alineada a la derecha
		if (p.idsOn) snprintf (buf, sizeof (buf), "%.2f", p.freq);
		else         snprintf (buf, sizeof (buf), "....");
		skp->SetTextAlign (oapi::Sketchpad::RIGHT, oapi::Sketchpad::TOP);
		skp->SetTextColor (p.idsOn ? COL_ACTIVE : COL_TEXT);
		skp->Text ((int)W - X_MARGIN, y, buf, (int)strlen (buf));
		skp->SetTextAlign (oapi::Sketchpad::LEFT, oapi::Sketchpad::TOP);
	}

	if (nPorts == 0) {
		skp->SetTextColor (COL_TEXT);
		const char *sin = "SIN PUERTOS";
		skp->Text (X_PORT, firstRowY, sin, (int)strlen (sin));
	}

	if (infoMsg[0]) {
		skp->SetTextColor (COL_ERROR);
		skp->Text (X_PORT, (int)H + Y_MSG, infoMsg, (int)strlen (infoMsg));
	}

	// Numero de pagina, una fila por encima del borde inferior
	int pages = (nPorts > 0) ? (nPorts + rowsPerPage - 1) / rowsPerPage : 1;
	snprintf (buf, sizeof (buf), "PG %d/%d", page + 1, pages);
	skp->SetTextColor (COL_HEADER);
	skp->Text (X_PORT, (int)H + Y_PAGE, buf, (int)strlen (buf));
}

void DomMFD::UpdateIDS (oapi::Sketchpad *skp)
{
	char buf[160];
	skp->SetTextAlign (oapi::Sketchpad::LEFT, oapi::Sketchpad::TOP);

	// Cabecera: indice de la API del puerto que se edita
	skp->SetTextColor (COL_HEADER);
	snprintf (buf, sizeof (buf), "IDS CONTROL - PORT %u", editDock);
	skp->Text (X_PORT, 26, buf, (int)strlen (buf));

	skp->SetTextColor (COL_ACTIVE);
	snprintf (buf, sizeof (buf), "%.2f MHz", ChToFreq (editCh));
	skp->Text (X_PORT, 60, buf, (int)strlen (buf));

	int dup = DuplicateOf (editCh);
	if (dup >= 0) {
		skp->SetTextColor (COL_ERROR);
		snprintf (buf, sizeof (buf), "WARNING: DUPLICATE IDS FREQUENCY - PORT %d", dup);
		skp->Text (X_PORT, 100, buf, (int)strlen (buf));
	}

	if (infoMsg[0]) {
		skp->SetTextColor (COL_ERROR);
		skp->Text (X_PORT, (int)H + Y_MSG, infoMsg, (int)strlen (infoMsg));
	}
}

// Etiquetas de los botones: maximo 3 caracteres.
// Cada posicion de la tabla corresponde al mismo indice de boton en ConsumeButton.
char *DomMFD::ButtonLabel (int bt)
{
	// Pagina principal
	static char l0[] = "UP";   // 0: fila anterior
	static char l1[] = "DN";   // 1: fila siguiente
	static char l2[] = "NXT";  // 2: pagina siguiente
	static char l3[] = "PRV";  // 3: pagina anterior
	static char l4[] = "IDS";  // 4: abrir IDS CONTROL
	static char l5[] = "EJT";  // 5: desacoplar
	static char *listLabel[6] = { l0, l1, l2, l3, l4, l5 };

	// IDS CONTROL
	static char i0[] = "<";    // 0: baja 1 MHz
	static char i1[] = ">";    // 1: sube 1 MHz
	static char i2[] = "<<";   // 2: baja 0.05 MHz
	static char i3[] = ">>";   // 3: sube 0.05 MHz
	static char i4[] = "SC-";  // 4: buscar libre hacia abajo
	static char i5[] = "SC+";  // 5: buscar libre hacia arriba
	static char i6[] = "RTN";  // 6: aplicar
	static char i7[] = "ESC";  // 7: descartar
	static char *idsLabel[8] = { i0, i1, i2, i3, i4, i5, i6, i7 };

	if (screen == SCR_IDS)
		return (bt >= 0 && bt < 8) ? idsLabel[bt] : NULL;
	return (bt >= 0 && bt < 6) ? listLabel[bt] : NULL;
}

// Descripciones de los botones, mostradas por Orbiter
int DomMFD::ButtonMenu (const MFDBUTTONMENU **menu) const
{
	static const MFDBUTTONMENU mnuList[6] = {
		{ "Fila anterior",    0, 0 },
		{ "Fila siguiente",   0, 0 },
		{ "Pagina siguiente", 0, 0 },
		{ "Pagina anterior",  0, 0 },
		{ "Control IDS",      0, 0 },
		{ "Desacoplar",       0, 0 }
	};
	static const MFDBUTTONMENU mnuIDS[8] = {
		{ "Baja 1 MHz",           0, 0 },
		{ "Sube 1 MHz",           0, 0 },
		{ "Baja 0.05 MHz",        0, 0 },
		{ "Sube 0.05 MHz",        0, 0 },
		{ "Buscar libre abajo",   0, 0 },
		{ "Buscar libre arriba",  0, 0 },
		{ "Aplicar (RTN)",        0, 0 },
		{ "Descartar (ESC)",      0, 0 }
	};

	if (screen == SCR_IDS) {
		if (menu) *menu = mnuIDS;
		return 8;
	}
	if (menu) *menu = mnuList;
	return 6;
}

bool DomMFD::ConsumeButton (int bt, int event)
{
	if (!(event & PANEL_MOUSE_LBDOWN)) return false;

	if (screen == SCR_IDS) {
		switch (bt) {
		case 0: { // <: baja 1 MHz
			int c = (int)editCh - CH_PER_MHZ;
			editCh = (DWORD)(c < CH_MIN ? CH_MIN : c);
			return true;
		}
		case 1: { // >: sube 1 MHz
			int c = (int)editCh + CH_PER_MHZ;
			editCh = (DWORD)(c > CH_MAX ? CH_MAX : c);
			return true;
		}
		case 2: // <<: baja 0.05 MHz
			if ((int)editCh > CH_MIN) editCh--;
			return true;
		case 3: // >>: sube 0.05 MHz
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
			InvalidateButtons ();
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
	case 5: // EJT
		EjectSelected ();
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

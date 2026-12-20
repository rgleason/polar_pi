#include "PolarDialog.h"
#include "polar_pi.h"
#include "Polar.h"
#include "PolarUi.h"

#include <wx/display.h>

#include <algorithm>
#include <math.h>  
#define PI 3.14159265

// wxCLOSE_BOX gives the "X" in the title bar; MSW also needs wxSYSTEM_MENU.
#define POLAR_DLG_STYLE wxCAPTION | wxCLOSE_BOX | wxSYSTEM_MENU | wxRESIZE_BORDER | wxCLIP_CHILDREN | wxFRAME_FLOAT_ON_PARENT

PolarDialog::PolarDialog( wxWindow* parent, polar_pi* pol )
:
PolarDlg( parent, wxID_ANY, _("Polar Diagram"), wxDefaultPosition, wxSize(1024,602), POLAR_DLG_STYLE )
{
	plugin = pol;

	// Declared by the generated GUI but never created there; Polar writes
	// the engine state into it while recording from NMEA.
	m_staticTextEngine = new wxStaticText( m_panel6, wxID_ANY, wxEmptyString );
	m_panel6->GetSizer()->Add( m_staticTextEngine, 0, wxALL|wxALIGN_CENTER_HORIZONTAL, 5 );

	polar = new Polar(this);

	timer = new wxTimer (this,500);
	this->Connect( timer->GetId(),wxEVT_TIMER, wxTimerEventHandler( PolarDialog::OnTimer ),NULL,this);

	timerRPM = new wxTimer (this,501);
	this->Connect( timerRPM->GetId(),wxEVT_TIMER, wxTimerEventHandler( PolarDialog::OnTimerRPM ),NULL,this);

	Bind( wxEVT_CLOSE_WINDOW, &PolarDialog::OnClose, this );

#ifdef __OCPN__ANDROID__
	BuildAndroidChrome();
#endif
	ApplyScaling();
	SetColorScheme();
	SetSize( DefaultSize() );
}

PolarDialog::~PolarDialog(void)
{
	timer->Stop();
	this->Disconnect( 500 ,wxEVT_TIMER, wxTimerEventHandler( PolarDialog::OnTimer ),NULL,this);
	this->Disconnect( 501 ,wxEVT_TIMER, wxTimerEventHandler( PolarDialog::OnTimerRPM ),NULL,this);
	delete timerRPM;
	delete timer;
}

void PolarDialog::OnClose( wxCloseEvent& event )
{
	// The "X" only hides the window, like the toolbar button does; the
	// plugin keeps it for the next time. DeInit destroys it for real.
	if ( event.CanVeto() && plugin )
	{
		event.Veto();
		plugin->OnPolarDialogClose();
		return;
	}
	event.Skip();
}

// Make every size that was a fixed pixel count follow the display DPI and
// the OpenCPN dialog font, so the window reads the same on any screen.
void PolarDialog::ApplyScaling()
{
	wxFont font = polar_ui::DialogFont( this );
	polar_ui::ApplyFont( this, font );

	m_gridEdit->SetDefaultCellFont( font );
	m_gridEdit->SetLabelFont( font );

	int tw = 0, th = 0;
	m_gridEdit->GetTextExtent( _T("00.00"), &tw, &th, NULL, NULL, &font );
	const int pad = polar_ui::DIP( this, 8 );
	const int col = std::max( polar_ui::DIP( this, 40 ), tw + pad );
	for ( int i = 0; i < m_gridEdit->GetNumberCols(); i++ )
		m_gridEdit->SetColSize( i, col );
	m_gridEdit->SetDefaultColSize( col, true );
	m_gridEdit->SetDefaultRowSize( std::max( polar_ui::DIP( this, 18 ), th + pad / 2 ), true );
	m_gridEdit->SetColLabelSize( std::max( polar_ui::DIP( this, 30 ), th + pad ) );

	int lw = 0, lh = 0;
	m_gridEdit->GetTextExtent( wxString::FromUTF8( "180\xC2\xB0" ), &lw, &lh, NULL, NULL, &font );
	m_gridEdit->SetRowLabelSize( std::max( polar_ui::DIP( this, 50 ), lw + pad ) );

	m_splitter1->SetMinimumPaneSize( polar_ui::DIP( this, 10 ) );
	m_panelPolar->SetMinSize( wxSize( polar_ui::DIP( this, 10 ), -1 ) );
	SetMinSize( polar_ui::DIP( this, wxSize( 320, 240 ) ) );

	m_panel6->Layout();
	Layout();
}

wxSize PolarDialog::DefaultSize()
{
	wxRect area = wxGetClientDisplayRect();
#ifdef __OCPN__ANDROID__
	if ( GetParent() )
		area = wxRect( GetParent()->GetScreenPosition(), GetParent()->GetClientSize() );
	wxSize size( area.width * 9 / 10, area.height * 9 / 10 );
#else
	int d = wxDisplay::GetFromWindow( GetParent() ? GetParent() : this );
	if ( d != wxNOT_FOUND )
		area = wxDisplay( d ).GetClientArea();
	wxSize size = polar_ui::DIP( this, wxSize( 1024, 602 ) );
	size.x = std::min( size.x, area.width * 9 / 10 );
	size.y = std::min( size.y, area.height * 9 / 10 );
#endif
	size.IncTo( GetMinSize() );
	return size;
}

int PolarDialog::DefaultSashPosition()
{
	// The diagram gets the larger share, but leave the grid usable on a
	// narrow (e.g. phone) window.
	int width = m_splitter1->GetClientSize().GetWidth();
	int sash = polar_ui::DIP( this, 400 );
	if ( width > 0 )
		sash = std::min( sash, width * 6 / 10 );
	return sash;
}

void PolarDialog::SetColorScheme()
{
	const wxColour bg = polar_ui::CanvasBackground();
	m_panelPolar->SetBackgroundColour( bg );
#ifdef __OCPN__ANDROID__
	polar_ui::StyleQt( m_panelPolar,
		QString( "QWidget { background-color: %1; }" ).arg( polar_ui::QtColour( bg ) ) );
	StyleAndroidChrome();
#endif
	m_panelPolar->Refresh();
}

#ifdef __OCPN__ANDROID__
void PolarDialog::BuildAndroidChrome()
{
	wxSizer* content = GetSizer();
	const int touch = polar_ui::DIP( this, 44 );

	m_androidHeader = new wxPanel( this, wxID_ANY );
	wxBoxSizer* row = new wxBoxSizer( wxHORIZONTAL );
	m_androidTitle = new wxStaticText( m_androidHeader, wxID_ANY, GetTitle() );
	row->Add( m_androidTitle, 1, wxALIGN_CENTER_VERTICAL|wxALL, polar_ui::DIP( this, 6 ) );
	m_androidClose = new wxButton( m_androidHeader, wxID_ANY, _T("X"), wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT );
	m_androidClose->SetToolTip( _("Close") );
	m_androidClose->Bind( wxEVT_BUTTON, [this]( wxCommandEvent& ) { Close(); } );
	row->Add( m_androidClose, 0, wxALIGN_CENTER_VERTICAL|wxLEFT|wxRIGHT, polar_ui::DIP( this, 8 ) );
	m_androidHeader->SetSizer( row );
	content->Insert( 0, m_androidHeader, 0, wxEXPAND );

	wxBoxSizer* footer = new wxBoxSizer( wxHORIZONTAL );
	footer->AddStretchSpacer();
	m_androidGrip = new wxPanel( this, wxID_ANY, wxDefaultPosition, wxSize( touch, touch ) );
	m_androidGrip->SetMinSize( wxSize( touch, touch ) );
	m_androidGrip->SetToolTip( _("Drag to resize") );
	footer->Add( m_androidGrip, 0 );
	content->Add( footer, 0, wxEXPAND );

	for ( wxWindow* w : { (wxWindow*)m_androidHeader, (wxWindow*)m_androidTitle } )
	{
		w->Bind( wxEVT_LEFT_DOWN, &PolarDialog::OnHeaderMouse, this );
		w->Bind( wxEVT_LEFT_UP, &PolarDialog::OnHeaderMouse, this );
		w->Bind( wxEVT_MOTION, &PolarDialog::OnHeaderMouse, this );
		w->Bind( wxEVT_MOUSE_CAPTURE_LOST, &PolarDialog::OnChromeCaptureLost, this );
	}
	m_androidGrip->Bind( wxEVT_LEFT_DOWN, &PolarDialog::OnGripMouse, this );
	m_androidGrip->Bind( wxEVT_LEFT_UP, &PolarDialog::OnGripMouse, this );
	m_androidGrip->Bind( wxEVT_MOTION, &PolarDialog::OnGripMouse, this );
	m_androidGrip->Bind( wxEVT_MOUSE_CAPTURE_LOST, &PolarDialog::OnChromeCaptureLost, this );
	m_androidGrip->Bind( wxEVT_PAINT, &PolarDialog::OnGripPaint, this );
}

void PolarDialog::StyleAndroidChrome()
{
	if ( !m_androidHeader )
		return;
	const wxColour bar = polar_ui::HostColour( "DILG1", wxColour( 212, 208, 200 ) );
	const wxColour field = polar_ui::HostColour( "DILG2", wxColour( 255, 255, 255 ) );
	const wxColour ink = polar_ui::HostColour( "DILG3", wxColour( 0, 0, 0 ) );
	// The close "X" is a plain glyph the size of the title text: same font
	// size as the title (stated explicitly, so the host's app-wide style
	// sheet cannot enlarge it), no border, no bold, no minimum touch size.
	const QFont titleFont = m_androidTitle->GetHandle()->font();
	const QString fontSize = titleFont.pixelSize() > 0
		? QString( "%1px" ).arg( titleFont.pixelSize() )
		: QString( "%1pt" ).arg( titleFont.pointSizeF() );
	polar_ui::StyleQt( m_androidHeader, QString(
		"QWidget { background-color: %1; color: %2; }"
		" QLabel { font-weight: bold; font-size: %4; }"
		" QPushButton { background-color: transparent; color: %2; border: none;"
		" padding: 0px; margin: 0px; min-width: 0px; min-height: 0px;"
		" font-weight: normal; font-size: %4; }"
		" QPushButton:pressed { background-color: %3; }" )
		.arg( polar_ui::QtColour( bar ), polar_ui::QtColour( ink ), polar_ui::QtColour( field ), fontSize ) );
	const int h = m_androidTitle->GetCharHeight();
	m_androidClose->SetMinSize( wxSize( h + polar_ui::DIP( this, 8 ), h ) );
	m_androidClose->SetSize( m_androidClose->GetMinSize() );
	m_androidHeader->Layout();
	polar_ui::StyleQt( m_androidGrip,
		QString( "QWidget { background-color: %1; }" ).arg( polar_ui::QtColour( bar ) ) );
	m_androidGrip->Refresh();
}

void PolarDialog::OnHeaderMouse( wxMouseEvent& event )
{
	wxWindow* source = wxDynamicCast( event.GetEventObject(), wxWindow );
	if ( !source )
		return;
	const wxPoint screen = source->ClientToScreen( event.GetPosition() );

	if ( event.LeftDown() )
	{
		m_dragSource = source;
		m_dragStartMouse = screen;
		m_dragStartPos = GetPosition();
		if ( !source->HasCapture() )
			source->CaptureMouse();
	}
	else if ( event.GetEventType() == wxEVT_MOTION && m_dragSource == source )
	{
		wxPoint pos = m_dragStartPos + ( screen - m_dragStartMouse );
		// Keep the title bar reachable so the window can always be moved back.
		const wxRect area = wxGetClientDisplayRect();
		const int keep = polar_ui::DIP( this, 48 );
		pos.x = std::max( area.x - GetSize().x + keep, std::min( pos.x, area.GetRight() - keep ) );
		pos.y = std::max( area.y, std::min( pos.y, area.GetBottom() - keep ) );
		Move( pos );
	}
	else if ( event.LeftUp() )
	{
		if ( source->HasCapture() )
			source->ReleaseMouse();
		m_dragSource = nullptr;
	}
}

void PolarDialog::OnGripMouse( wxMouseEvent& event )
{
	const wxPoint screen = m_androidGrip->ClientToScreen( event.GetPosition() );

	if ( event.LeftDown() )
	{
		m_dragSource = m_androidGrip;
		m_dragStartMouse = screen;
		m_dragStartSize = GetSize();
		if ( !m_androidGrip->HasCapture() )
			m_androidGrip->CaptureMouse();
	}
	else if ( event.GetEventType() == wxEVT_MOTION && m_dragSource == m_androidGrip )
	{
		const wxRect area = wxGetClientDisplayRect();
		wxSize size = m_dragStartSize + wxSize( screen.x - m_dragStartMouse.x, screen.y - m_dragStartMouse.y );
		size.IncTo( GetMinSize() );
		size.DecTo( wxSize( area.GetRight() - GetPosition().x + 1, area.GetBottom() - GetPosition().y + 1 ) );
		SetSize( size );
		Layout();
	}
	else if ( event.LeftUp() )
	{
		if ( m_androidGrip->HasCapture() )
			m_androidGrip->ReleaseMouse();
		m_dragSource = nullptr;
	}
}

void PolarDialog::OnChromeCaptureLost( wxMouseCaptureLostEvent& event )
{
	m_dragSource = nullptr;
}

void PolarDialog::OnGripPaint( wxPaintEvent& event )
{
	wxPaintDC dc( m_androidGrip );
	const wxSize sz = m_androidGrip->GetClientSize();
	const wxColour ink = polar_ui::HostColour( "DILG3", wxColour( 0, 0, 0 ) );
	dc.SetPen( wxPen( ink, polar_ui::DIP( this, 2 ) ) );
	const int inset = polar_ui::DIP( this, 6 );
	const int step = std::max( 2, ( std::min( sz.x, sz.y ) - 2 * inset ) / 3 );
	for ( int i = 1; i <= 3; i++ )
	{
		const int d = i * step;
		dc.DrawLine( sz.x - inset - d, sz.y - inset, sz.x - inset, sz.y - inset - d );
	}
}
#endif

void PolarDialog::OnToggleButtonRecord( wxCommandEvent& event )
{
	setToggleButtonRecord(event.IsChecked());
}

void PolarDialog::setToggleButtonRecord(bool status)
{
	const static wxString startstop[2] = {_("Start"),_("Stop")};
	polar->nmea = status;
	this->m_toggleBtnRecord->SetLabel(_("Record ")+startstop[status]);
	if(!status)
		timer->Stop();
	else
		timer->Start(1000);
}

void PolarDialog::OnButtonClickClearData(wxCommandEvent& event)
{
	m_gridEdit->ClearGrid();
	polar->reset();
	m_panelPolar->Refresh();
}

void PolarDialog::OnTimerRPM(wxTimerEvent& event)
{
	if(polar->mode == 1 && polar->engineRunning)
	{
		wxTimeSpan sp = wxDateTime::Now().Subtract(polar->dtRPM);
		if(sp.GetSeconds() > 5)
		{
			polar->engineRunning = false;
			polar->setEngineStatus(_T("OFF"));
		}
	}
}

void PolarDialog::OnTimer(wxTimerEvent& event)
{
	event.Skip();
	timer->Stop();
	
	if(!polar->insert())
		polar->timeout--;

	if(polar->timeout == 0)
	{
		polar->windAngle = -1;
		polar->windReference = wxEmptyString;
		polar->windSpeed = -1;
		polar->speedoSpeed = -1;
		polar->gpsSpeed = -1;
	}
	timer->Start(1000);
}

void PolarDialog::PolarDlgOnInitDialog( wxInitDialogEvent& event )
{
//	m_splitter1->Unsplit();
/*	m_gridEdit->GetGridCornerLabelWindow()->SetFocus();
	m_gridEdit->GetGridCornerLabelWindow()->SetForegroundColour(wxColour(0,0,0));
	m_gridEdit->GetGridCornerLabelWindow()->SetLabel(wxString((_("TWA/TWS"))));
	m_gridEdit->GetGridCornerLabelWindow()->Refresh();
*/
}

void PolarDialog::OnPaintPolar( wxPaintEvent& event )
{
	wxPaintDC dc(m_panelPolar);
	polar->dc = &dc;
	polar->createDiagram(dc);
    polar->Render();
}

void PolarDialog::OnSizePolar( wxSizeEvent& event )
{
	m_panelPolar->Fit();
	m_panelPolar->Refresh();
}

void PolarDialog::OnSizePolarDlg( wxSizeEvent& event )
{
	Layout();
	Refresh();
//	m_panelPolar->Fit();
//	m_panelPolar->Refresh();
}

void PolarDialog::OnButtonCreatePolar( wxCommandEvent& event )
{
	polar->createPolar();
}

void PolarDialog::OnChoicePolarKnots( wxCommandEvent& event )
{
	polar->knots = wxAtof(event.GetString());
	m_panelPolar->Refresh();
}

void PolarDialog::OnChoiceDegreesPolar( wxCommandEvent& event )
{
	polar->degrees = wxAtof(event.GetString());
	m_panelPolar->Refresh();
}

void PolarDialog::OnButtonClickSavePolar( wxCommandEvent& event )
{
	polar->save();
}

void PolarDialog::OnChoiceWindPolar( wxCommandEvent& event )
{
	m_panelPolar->Refresh();
}

void PolarDialog::OnButtonClickFilterPolar( wxCommandEvent& event )
{
	polar->showDlg();
}

void PolarDialog::OnChoiceSourcePolar( wxCommandEvent& event )
{
	polar->source(event.GetSelection());
}

void PolarDialog::OnSplitterSashPosChanged( wxSplitterEvent& event )
{
	m_panelPolar->Refresh();
	m_splitter1->GetWindow2()->Update();
}

void PolarDialog::OnChoiceMode( wxCommandEvent& event )
{
	static int sel = -1;

	if(event.GetSelection() == 0 && plugin->opt->abrSails.Count() == 0)
	{
		wxMessageBox(_("The plugin logbookkonni isn't installed\n\nIt's needed to collect wind/speed-data from all available logbooks\n\nThe create-button is hidden and the mode isn't useable"));
		m_choiceMode->SetSelection((sel==-1)?sel = 1:sel);
		return;
	}

	sel = event.GetSelection();
	polar->setMode(sel);
}

void PolarDialog::OnGridCellChange( wxGridEvent& event )
{
	wxString s = m_gridEdit->GetCellValue(event.GetRow(),event.GetCol());
	polar->setValue(s,event.GetRow(),event.GetCol(),true);
	bool comma = false;

	if(!s.IsEmpty())
	{
		if(s.Contains(_T(",")))
		{
			s.Replace(_T(","),_T("."));
			comma = true;
		}
		s = wxString::Format(_T("%.2f"),wxAtof(s));
		if(comma)
			s.Replace(_T("."),_T(","));

/*       m_gridEdit->SetCellValue(s,event.GetRow(),event.GetCol()); */
		m_gridEdit->SetCellValue(event.GetRow(), event.GetCol(), s);
	}
	event.Skip();
}

void PolarDialog::OnSizesplitter1( wxSizeEvent& event )
{
	int pos = this->m_splitter1->GetSashPosition();
	this->m_splitter1->SetSashPosition(pos+1);
	this->m_splitter1->SetSashPosition(pos);
}

void PolarDialog::OnButtonClickLoad( wxCommandEvent& event )
{
	polar->loadPolar();
}

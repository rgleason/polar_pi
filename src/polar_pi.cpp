/******************************************************************************
 *
 * Project:  OpenCPN
 * Purpose:  Polar Plugin
 * Author:   David Register
 *
 ***************************************************************************
 *   Copyright (C) 2010 by David S. Register   *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, write to the                         *
 *   Free Software Foundation, Inc.,                                       *
 *   51 Franklin Street, Fifth Floor, Boston, MA 02110-1301,  USA.             *
 ***************************************************************************
 */


#include "wx/wxprec.h"

#ifndef  WX_PRECOMP
  #include "wx/wx.h"
#include <wx/glcanvas.h>
#endif //precompiled headers

#include <wx/tokenzr.h>
#include <wx/fileconf.h>

#include "polar_pi.h"
#include "PolarDialog.h"
#include "Polar.h"
#include "Options.h"
#include "PolarUi.h"

#include <wx/display.h>
#include <algorithm>

#include "wx/jsonreader.h"
#include "wx/jsonwriter.h"
#include "icons.h"

// the class factories, used to create and destroy instances of the PlugIn

extern "C" DECL_EXP opencpn_plugin* create_pi(void *ppimgr)
{
#ifdef __OCPN__ANDROID__
    // Android plugins link a private copy of wxWidgets whose stock lists
    // (colour database, pens, brushes) the host's wxApp never initialises.
    if (!wxTheColourDatabase) wxInitializeStockLists();
#endif
    return new polar_pi(ppimgr);
}

extern "C" DECL_EXP void destroy_pi(opencpn_plugin* p)
{
    delete p;
}


polar_pi::polar_pi(void *ppimgr)
      :opencpn_plugin_118(ppimgr)
{
      // Create the PlugIn icons
      initialize_images();
	  
 // From shipdriver to read panel icon file
    wxFileName fn;

    auto path = GetPluginDataDir("polar_pi");
    fn.SetPath(path);
    fn.AppendDir("data");
    fn.SetFullName("polar_panel.png");

    path = fn.GetFullPath();

    wxInitAllImageHandlers();

    wxLogDebug(wxString("Using icon path: ") + path);
    if (!wxImage::CanRead(path)) {
       wxLogDebug("Initiating image handlers.");
       wxInitAllImageHandlers();
    }
	
   wxImage panelIcon(path);
   if (panelIcon.IsOk()) {
      m_panelBitmap = wxBitmap(panelIcon);
   }
    else {
       wxLogWarning("Polar_pi panel icon has NOT been loaded");
   }
	   
 // End of from Shipdriver	  
	  
}


polar_pi::~polar_pi(void)
{
      delete _img_Polar;
}

//          PlugIn initialization and de-init


int polar_pi::Init(void)
{

      AddLocaleCatalog( _T("opencpn-polar_pi") );

      // Set some default private member parameters
      m_Polar_dialog_x = 0;
      m_Polar_dialog_y = 0;
      m_Polar_dialog_sx = 200;
      m_Polar_dialog_sy = 200;
      m_pPolarDialog = NULL;
      m_bShowPolar = false;

	  opt = new Options();
	  opt->meter = _T("m");
	  opt->feet  = _T("ft");

	  opt->abrSails.Clear();
	  opt->sailsName.Clear();

      ::wxDisplaySize(&m_display_width, &m_display_height);

      //  Get a pointer to the opencpn configuration object
      m_pconfig = GetOCPNConfigObject();

     // And load the configuration items
     LoadConfig();

    // Get a pointer to the opencpn display canvas, to use as a parent for the Polar dialog
      m_parent_window = GetOCPNCanvasWindow();


   //    This PlugIn needs a toolbar icon, so request its insertion if enabled locally
    //         Create the Context Menu Items
    //         In order to avoid an ASSERT on msw debug builds,
    //         we need to create a dummy menu to act as a surrogate parent of the created MenuItems
    //         The Items will be re-parented when added to the real context menu

   wxMenu dummy_menu;
// For SVG Icon Use

#ifdef PLUGIN_USE_SVG
        // This PlugIn needs a toolbar icon, so request SVG insertion
  		 //extern "C"  DECL_EXP
       m_leftclick_tool_id = InsertPlugInToolSVG( _T( "Polar" ),
            _svg_polar, _svg_polar_toggled, _svg_polar_toggled,
             wxITEM_CHECK, _("Polar"), _T( "" ), NULL, POLAR_TOOL_POSITION, 0, this);
#else
        m_leftclick_tool_id  = InsertPlugInTool( _T(""),
	       _img_Polar, _img_Polar,
		    wxITEM_CHECK, _("Polar"), _T( "" ), NULL, POLAR_TOOL_POSITION, 0, this);
#endif

//      wxMenuItem *pmi = new wxMenuItem(NULL, -1, _("PlugIn Item"));
//      int miid = AddCanvasContextMenuItem(pmi, (PlugInCallBackFunction )&s_ContextMenuCallback);
//      SetCanvasContextMenuItemViz(miid, true);

 

      return (WANTS_TOOLBAR_CALLBACK |
           INSTALLS_TOOLBAR_TOOL     |
           WANTS_CONFIG              |
		   WANTS_NMEA_SENTENCES      |
		   WANTS_NMEA_EVENTS		 |
           WANTS_PREFERENCES		 |
		   WANTS_PLUGIN_MESSAGING
            );
}

bool polar_pi::DeInit(void)
{
//      printf("polar_pi DeInit()\n");
      if(m_pPolarDialog) {
        m_pPolarDialog->Close();
        delete m_pPolarDialog;
        m_pPolarDialog = NULL;
      }

      return true;
}


// This one does not look right ENGINEBUTTON   Enginestatus???
void polar_pi::SetPluginMessage(wxString &message_id, wxString &message_body)
{
      if(message_id == _T("LOGBOOK_ENGINEBUTTON1"))
      {
		if(m_pPolarDialog)
			m_pPolarDialog->polar->setEngineStatus(message_body);
      }
}

int polar_pi::GetAPIVersionMajor()
{
      return OCPN_API_VERSION_MAJOR;
}

int polar_pi::GetAPIVersionMinor()
{
      return OCPN_API_VERSION_MINOR;
}

int polar_pi::GetPlugInVersionMajor()
{
      return PLUGIN_VERSION_MAJOR;
}

int polar_pi::GetPlugInVersionMinor()
{
      return PLUGIN_VERSION_MINOR;
}

int polar_pi::GetPlugInVersionPatch()
{
      return PLUGIN_VERSION_PATCH;
}

int polar_pi::GetPlugInVersionPost()
{
      return PLUGIN_VERSION_TWEAK;
}

wxString polar_pi::GetCommonName()
{
	 return _T(PLUGIN_COMMON_NAME);
}


wxString polar_pi::GetShortDescription()
{
   return _(PLUGIN_SHORT_DESCRIPTION);
}

wxString polar_pi::GetLongDescription()
{
     return _(PLUGIN_LONG_DESCRIPTION);
}

//wxBitmap *polar_pi::GetPlugInBitmap()
//{
//      return _img_Polar;
//}

// Shipdriver uses the polar_panel.png file to make the bitmap.

wxBitmap* polar_pi::GetPlugInBitmap()
{
    // Render the panel icon for the display's DPI, from the SVG when possible.
    if (!m_panelBitmapScaled) {
        m_panelBitmapScaled = true;
        const int px = polar_ui::DIP(GetOCPNCanvasWindow(), 32);
        wxFileName fn;
        fn.SetPath(GetPluginDataDir("polar_pi"));
        fn.AppendDir("data");
        fn.SetFullName("polar_panel.svg");
        wxBitmap svg;
        if (fn.FileExists())
            svg = GetBitmapFromSVGFile(fn.GetFullPath(), px, px);
        if (svg.IsOk())
            m_panelBitmap = svg;
        else if (m_panelBitmap.IsOk() && m_panelBitmap.GetWidth() != px) {
            wxImage img = m_panelBitmap.ConvertToImage();
            img.Rescale(px, px * img.GetHeight() / img.GetWidth(), wxIMAGE_QUALITY_HIGH);
            m_panelBitmap = wxBitmap(img);
        }
    }
    return &m_panelBitmap;
}

// End of shipdriver process

int polar_pi::GetToolbarToolCount(void)
{
      return 1;
}

void polar_pi::ShowPreferencesDialog( wxWindow* parent )
{
      wxDialog *dialog = new wxDialog( parent, wxID_ANY, _("Polar Preferences"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE );

    //      Build Polar. Page for Toolbox
    int border_size = 4;

    wxBoxSizer* itemBoxSizerPolarPanel = new wxBoxSizer(wxVERTICAL);
    dialog->SetSizer(itemBoxSizerPolarPanel);

    //  Polar toolbox icon checkbox
    wxStaticBox* itemStaticBoxSizerPolarStatic = new wxStaticBox(dialog, wxID_ANY, _("Polar"));
    wxStaticBoxSizer* itemStaticBoxSizerPolar = new wxStaticBoxSizer(itemStaticBoxSizerPolarStatic, wxVERTICAL);
    itemBoxSizerPolarPanel->Add(itemStaticBoxSizerPolar, 0, wxGROW|wxALL, border_size);

    //m_pPolarShowIcon = new wxCheckBox( dialog, -1, _("Show Polar icon"), wxDefaultPosition, wxSize(-1, -1), 0 );
    //itemStaticBoxSizerPolar->Add(m_pPolarShowIcon, 1, wxALIGN_LEFT|wxALL, border_size);

    m_pPolarUseMS = new wxCheckBox( dialog, -1, _("Show metres/sec for Wind Speed"));
    itemStaticBoxSizerPolar->Add(m_pPolarUseMS, 1, wxALIGN_LEFT|wxALL, border_size);

    m_pPolarUseMS->SetValue(m_bPolarUseMS);


      wxStdDialogButtonSizer* DialogButtonSizer = dialog->CreateStdDialogButtonSizer(wxOK|wxCANCEL);
      itemBoxSizerPolarPanel->Add(DialogButtonSizer, 0, wxALIGN_RIGHT|wxALL, 5);

      polar_ui::ApplyFont(dialog, polar_ui::DialogFont(dialog));
      dialog->Fit();

      if(dialog->ShowModal() == wxID_OK)
      {
            if(m_bPolarUseMS != m_pPolarUseMS->GetValue())
            {
                  m_bPolarUseMS = m_pPolarUseMS->GetValue();

                  if(m_pPolarDialog)
                  {
                    StorePolarDialogGeometry();
                    delete m_pPolarDialog;
                    m_pPolarDialog = NULL;

                    CreatePolarDialog();
                    if(m_bShowPolar)
                        m_pPolarDialog->Show();   // Show modeless, so it stays on the screen
                    SetToolbarItemState( m_leftclick_tool_id, m_bShowPolar );
                  }
                  else
                    SetToolbarItemState( m_leftclick_tool_id, false );

            }

            SaveConfig();
      }
	  delete dialog;
}

void polar_pi::OnToolbarToolCallback(int id)
{
//      printf("polar_pi ToolCallBack()\n");
//     ::wxBell();

      //Toggle Polar display
      m_bShowPolar = !m_bShowPolar;

      // show the Polar dialog
      if(NULL == m_pPolarDialog)
            CreatePolarDialog();

      //    Toggle dialog?
      if(m_bShowPolar)
            m_pPolarDialog->Show();
      else
      {
            StorePolarDialogGeometry();
            m_pPolarDialog->Hide();
            SaveConfig();
      }


      // Toggle is handled by the toolbar but we must keep plugin manager b_toggle updated
      // to actual status to ensure correct status upon toolbar rebuild
      SetToolbarItemState( m_leftclick_tool_id, m_bShowPolar );


}

void polar_pi::CreatePolarDialog()
{
      m_pPolarDialog = new PolarDialog(m_parent_window, this);
      if(opt->sailsName.Count() == 0)
      {
            m_pPolarDialog->m_buttonFilterPolar->Hide();
            m_pPolarDialog->m_button61->Hide();
            m_pPolarDialog->m_staticline421->Hide();
            m_pPolarDialog->m_choiceMode->SetSelection(1); // to NMEA
            m_pPolarDialog->polar->setMode(1); // to NMEA
      }
      else
            m_pPolarDialog->m_splitter1->Unsplit();

      ApplyPolarDialogGeometry();
      m_pPolarDialog->Hide();
}

// Put the dialog back where the user left it, if that place is still on a
// display; otherwise use the DPI-scaled default size, centred on OpenCPN.
void polar_pi::ApplyPolarDialogGeometry()
{
      if(!m_pPolarDialog)
            return;

      if(m_Polar_dialog_sx > 0 && m_Polar_dialog_sy > 0)
      {
            wxSize size(m_Polar_dialog_sx, m_Polar_dialog_sy);
            size.IncTo(m_pPolarDialog->GetMinSize());
            // The title bar must be on screen so the window can be moved.
            wxPoint title(m_Polar_dialog_x + std::min(size.x / 2, polar_ui::DIP(m_pPolarDialog, 100)),
                          m_Polar_dialog_y + polar_ui::DIP(m_pPolarDialog, 10));
            wxRect area;
            bool visible;
#ifdef __OCPN__ANDROID__
            area = wxGetClientDisplayRect();
            visible = area.Contains(title);
#else
            int d = wxDisplay::GetFromPoint(title);
            visible = d != wxNOT_FOUND;
            if(visible)
                  area = wxDisplay(d).GetClientArea();
#endif
            if(visible)
            {
                  size.DecTo(area.GetSize());
                  m_pPolarDialog->SetSize(m_Polar_dialog_x, m_Polar_dialog_y, size.x, size.y);
                  return;
            }
      }

      m_pPolarDialog->SetSize(m_pPolarDialog->DefaultSize());
      m_pPolarDialog->CentreOnParent();
}

void polar_pi::StorePolarDialogGeometry()
{
      if(!m_pPolarDialog || !m_pPolarDialog->IsShown() || m_pPolarDialog->IsIconized()
         || m_pPolarDialog->IsMaximized())
            return;
      wxRect r = m_pPolarDialog->GetRect();
      m_Polar_dialog_x = r.x;
      m_Polar_dialog_y = r.y;
      m_Polar_dialog_sx = r.width;
      m_Polar_dialog_sy = r.height;
}

void polar_pi::OnPolarDialogClose()
{
      SetToolbarItemState( m_leftclick_tool_id, false );

      StorePolarDialogGeometry();
      if(m_pPolarDialog)
            m_pPolarDialog->Hide();

      m_bShowPolar = false;

      SaveConfig();
}

void polar_pi::SetNMEASentence(wxString &sentence)
{
	if(m_pPolarDialog && m_pPolarDialog->polar->nmea)
      {
		  m_pPolarDialog->polar->setSentence(sentence);
      }
}

void polar_pi::SetPositionFix(PlugIn_Position_Fix &pfix)
{
}

bool polar_pi::LoadConfig(void)
{
      wxFileConfig *pConf = (wxFileConfig *)m_pconfig;

      if(pConf)
      {
            pConf->SetPath ( _T( "/PlugIns/Polar" ) );

            pConf->Read ( _T( "PolarUseMS" ),     &m_bPolarUseMS, 0 );


            // Saved by 1.2.40 and later; -1 means "use the DPI-scaled default".
            m_Polar_dialog_sx = pConf->Read ( _T ( "DialogSizeX" ), -1L );
            m_Polar_dialog_sy = pConf->Read ( _T ( "DialogSizeY" ), -1L );
            m_Polar_dialog_x =  pConf->Read ( _T ( "DialogPosX" ), -1L );
            m_Polar_dialog_y =  pConf->Read ( _T ( "DialogPosY" ), -1L );

//            if((m_Polar_dialog_x < 0) || (m_Polar_dialog_x > m_display_width))
//                  m_Polar_dialog_x = 5;
//            if((m_Polar_dialog_y < 0) || (m_Polar_dialog_y > m_display_height))
//                  m_Polar_dialog_y = 5;

            //pConf->SetPath ( _T ( "/PlugIns/Polar/Directories" ) );
            pConf->Read ( _T ( "PolarDirectory" ), &m_Polar_dir );

			pConf->SetPath ( _T( "/PlugIns/Logbook" ) );
			wxString sails = wxEmptyString;
			pConf->Read ( _T ( "Sails" ), &sails);
			if(!sails.IsEmpty())
			{
				wxStringTokenizer tkz(sails,_T(","));
				if(wxString(sails.GetChar(0)).IsNumber())
				{
					opt->rowGap = wxAtoi(tkz.GetNextToken());
					opt->colGap = wxAtoi(tkz.GetNextToken());
				}

				for(int i = 0; i < 14; i++)
				{
					opt->abrSails.Add(tkz.GetNextToken());
					opt->sailsName.Add(tkz.GetNextToken());
					opt->bSailIsChecked[i] = (wxAtoi(tkz.GetNextToken())?true:false);
				}
			}
            return true;
      }
      else
            return false;
}

bool polar_pi::SaveConfig(void)
{
      wxFileConfig *pConf = (wxFileConfig *)m_pconfig;

      if(pConf)
      {
            pConf->SetPath ( _T ( "/PlugIns/Polar" ) );
            pConf->Write ( _T ( "PolarUseMS" ),    m_bPolarUseMS );

            pConf->Write ( _T ( "DialogSizeX" ),  m_Polar_dialog_sx );
            pConf->Write ( _T ( "DialogSizeY" ),  m_Polar_dialog_sy );
            pConf->Write ( _T ( "DialogPosX" ),   m_Polar_dialog_x );
            pConf->Write ( _T ( "DialogPosY" ),   m_Polar_dialog_y );

           // pConf->SetPath ( _T ( "/Directories" ) );
            pConf->Write ( _T ( "PolarDirectory" ), m_Polar_dir );

            return true;
      }
      else
            return false;
}

void polar_pi::SetColorScheme(PI_ColorScheme cs)
{
      if(!m_pPolarDialog)
            return;
      DimeWindow(m_pPolarDialog);
      m_pPolarDialog->SetColorScheme();   // redraw the diagram in the new palette
}

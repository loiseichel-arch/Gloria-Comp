; Windows: ONE installer for the four Planet Gloria plug-ins.
;   PlanetGloria-<date>-windows-setup.exe
; Built by the Bundle workflow (GitHub Actions) with Inno Setup:
;   ISCC /DDate=2026-11-29 /DPartsDir=...\parts /DVerGloriaComp=0.2.0 ... installer\bundle\bundle.iss
; Each plug-in: VST3 + app ticked, AAX unticked. The files of the old names
; (Slapdash, Malade, Gloriaverb) are deleted first.

#ifndef Date
  #define Date "dev"
#endif
#ifndef PartsDir
  #error PartsDir is not defined
#endif
#ifndef VerGloriaComp
  #define VerGloriaComp "?"
#endif
#ifndef VerGloriaVerb
  #define VerGloriaVerb "?"
#endif
#ifndef VerGloriaSat
  #define VerGloriaSat "?"
#endif
#ifndef VerGloriaVib
  #define VerGloriaVib "?"
#endif

[Setup]
AppId=PlanetGloria.Bundle
AppName=Planet Gloria plug-ins
AppVersion={#Date}
AppVerName=Planet Gloria plug-ins {#Date}
AppPublisher=Planet Gloria
DefaultDirName={autopf}\Planet Gloria
DisableDirPage=yes
DisableProgramGroupPage=yes
OutputBaseFilename=PlanetGloria-{#Date}-windows-setup
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName=Planet Gloria plug-ins
ShowLanguageDialog=auto

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"

[Types]
Name: "full"; Description: "VST3 + app, all four plug-ins"
Name: "custom"; Description: "Custom"; Flags: iscustom

#define Plug(Name, Ver) \
  'Name: "' + LowerCase(Name) + '"; Description: "' + Name + ' ' + Ver + '"; Types: full custom' + NewLine + \
  'Name: "' + LowerCase(Name) + '\vst3"; Description: "VST3 plug-in"; Types: full custom' + NewLine + \
  'Name: "' + LowerCase(Name) + '\app"; Description: "' + Name + ' app (standalone)"; Types: full custom' + NewLine + \
  'Name: "' + LowerCase(Name) + '\aax"; Description: "AAX plug-in (Pro Tools, needs PACE signing)"; Types: custom' + NewLine

[Components]
#emit Plug("GloriaComp", VerGloriaComp)
#emit Plug("GloriaVerb", VerGloriaVerb)
#emit Plug("GloriaSat", VerGloriaSat)
#emit Plug("GloriaVib", VerGloriaVib)

[InstallDelete]
; old names (Gloriaverb -> GloriaVerb is the same name for Windows: deleted, then installed again)
Type: filesandordirs; Name: "{commoncf64}\VST3\Slapdash.vst3"; Components: gloriasat\vst3
Type: filesandordirs; Name: "{commoncf64}\Avid\Audio\Plug-Ins\Slapdash.aaxplugin"; Components: gloriasat\aax
Type: filesandordirs; Name: "{autopf}\Planet Gloria\Slapdash"; Components: gloriasat\app
Type: filesandordirs; Name: "{commoncf64}\VST3\Malade.vst3"; Components: gloriavib\vst3
Type: filesandordirs; Name: "{commoncf64}\Avid\Audio\Plug-Ins\Malade.aaxplugin"; Components: gloriavib\aax
Type: filesandordirs; Name: "{autopf}\Planet Gloria\Malade"; Components: gloriavib\app
Type: filesandordirs; Name: "{commoncf64}\VST3\Gloriaverb.vst3"; Components: gloriaverb\vst3
Type: filesandordirs; Name: "{commoncf64}\Avid\Audio\Plug-Ins\Gloriaverb.aaxplugin"; Components: gloriaverb\aax
Type: files; Name: "{autoprograms}\Slapdash.lnk"
Type: files; Name: "{autoprograms}\Malade.lnk"

#define Files(Name) \
  'Source: "' + PartsDir + '\' + Name + '\VST3\' + Name + '.vst3\*"; DestDir: "{commoncf64}\VST3\' + Name + '.vst3"; Components: ' + LowerCase(Name) + '\vst3; Flags: ignoreversion recursesubdirs createallsubdirs' + NewLine + \
  'Source: "' + PartsDir + '\' + Name + '\Standalone\' + Name + '.exe"; DestDir: "{app}\' + Name + '"; Components: ' + LowerCase(Name) + '\app; Flags: ignoreversion' + NewLine + \
  'Source: "' + PartsDir + '\' + Name + '\AAX\' + Name + '.aaxplugin\*"; DestDir: "{commoncf64}\Avid\Audio\Plug-Ins\' + Name + '.aaxplugin"; Components: ' + LowerCase(Name) + '\aax; Flags: ignoreversion recursesubdirs createallsubdirs skipifsourcedoesntexist' + NewLine

[Files]
#emit Files("GloriaComp")
#emit Files("GloriaVerb")
#emit Files("GloriaSat")
#emit Files("GloriaVib")
; Licences of the fonts embedded in the plug-ins (SIL Open Font License).
Source: "..\..\Assets\Fonts\OFL-*.txt"; DestDir: "{app}\Licenses"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\GloriaComp"; Filename: "{app}\GloriaComp\GloriaComp.exe"; Components: gloriacomp\app
Name: "{autoprograms}\GloriaVerb"; Filename: "{app}\GloriaVerb\GloriaVerb.exe"; Components: gloriaverb\app
Name: "{autoprograms}\GloriaSat"; Filename: "{app}\GloriaSat\GloriaSat.exe"; Components: gloriasat\app
Name: "{autoprograms}\GloriaVib"; Filename: "{app}\GloriaVib\GloriaVib.exe"; Components: gloriavib\app

; Instalador Windows do M08 (Inno Setup 6)
#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif
#ifndef ArtefactsDir
  #define ArtefactsDir "..\..\build\M08_artefacts\Release"
#endif

[Setup]
AppId={{6B1E2C7A-08A8-4C2E-9D57-3F0B5E8C2A41}
AppName=M08
AppVersion={#AppVersion}
AppVerName=M08 {#AppVersion}
AppPublisher=Green View
AppPublisherURL=https://www.greenviewrecords.com.br
AppSupportURL=https://www.greenviewrecords.com.br
AppCopyright=Todos os direitos reservados em nome de Green View.
DefaultDirName={autopf}\Green View\M08
DefaultGroupName=Green View
DisableProgramGroupPage=yes
DisableWelcomePage=no
OutputDir=..\..\dist
OutputBaseFilename=M08-{#AppVersion}-Windows-Instalador
SetupIconFile=setup.ico
UninstallDisplayIcon={app}\M08.exe
WizardStyle=modern
WizardSizePercent=110
WizardImageFile=wizard_100.bmp,wizard_125.bmp,wizard_150.bmp,wizard_175.bmp,wizard_200.bmp
WizardSmallImageFile=small_100.bmp,small_125.bmp,small_150.bmp,small_175.bmp,small_200.bmp
WizardImageStretch=no
Compression=lzma2/max
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
VersionInfoCompany=Green View
VersionInfoCopyright=Todos os direitos reservados em nome de Green View.
VersionInfoDescription=M08 - Instalador

[Languages]
Name: "ptbr"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"

[Messages]
WelcomeLabel1=Bem-vindo ao M08
WelcomeLabel2=Sampler de bateria com 16 pads e 9 kits de fábrica: Rap, Trap, G-Funk, Boombap, Funk, RnB, Drill, Lo-Fi e Efeitos.%n%n• Plugin VST3 — FL Studio, Ableton, Reaper, Studio One, Cubase%n• Aplicativo standalone%n%nFeche sua DAW antes de continuar.%n%n%nwww.greenviewrecords.com.br%n© 2026 Todos os direitos reservados em nome de Green View.
FinishedHeadingLabel=M08 instalado
FinishedLabelNoIcons=Abra sua DAW e procure por "M08" na lista de instrumentos (VST3). Se ele não aparecer, peça para a DAW procurar plugins novamente.%n%nwww.greenviewrecords.com.br%n© 2026 Todos os direitos reservados em nome de Green View.
FinishedLabel=Abra sua DAW e procure por "M08" na lista de instrumentos (VST3). Se ele não aparecer, peça para a DAW procurar plugins novamente.%n%nwww.greenviewrecords.com.br%n© 2026 Todos os direitos reservados em nome de Green View.

[Types]
Name: "full"; Description: "Instalação completa"
Name: "custom"; Description: "Personalizada"; Flags: iscustom

[Components]
Name: "vst3"; Description: "Plugin VST3"; Types: full custom; Flags: fixed
Name: "app"; Description: "Aplicativo standalone (sem DAW)"; Types: full custom

[Tasks]
Name: "desktopicon"; Description: "Criar atalho na área de trabalho"; Components: app

[Files]
Source: "{#ArtefactsDir}\VST3\M08.vst3\*"; DestDir: "{commoncf64}\VST3\M08.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#ArtefactsDir}\Standalone\M08.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\M08"; Filename: "{app}\M08.exe"; Components: app
Name: "{autodesktop}\M08"; Filename: "{app}\M08.exe"; Tasks: desktopicon

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\M08.vst3"

[Run]
Filename: "{app}\M08.exe"; Description: "Abrir o M08 agora"; Components: app; Flags: nowait postinstall skipifsilent unchecked

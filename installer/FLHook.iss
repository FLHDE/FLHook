; Creates dist\FLHook-setup.exe, which installs FLHook and all plugins into the server of a Freelancer that is already there.
; "cmake --build --preset installer" compiles everything and runs this. See "Building the Installer" in docs/CONTRIBUTING.md.

#ifndef Redistributable
	#error Start this with "cmake --build --preset installer", which knows where the Visual C++ Redistributable is.
#endif

#define Release "..\dist\Release"
#define Version GetStringFileInfo(Release + "\FLHook.dll", PRODUCT_VERSION)
#if Version == ""
	#error FLHook.dll has no version.
#endif

[Setup]
AppName=FLHook: HD Edition
AppVersion={#Version}
AppPublisher=FLHDE
AppPublisherURL=https://github.com/FLHDE/FLHook
; Windows only knows versions with numbers. The other two are for people.
VersionInfoVersion={#GetVersionNumbersString(Release + "\FLHook.dll")}
VersionInfoTextVersion={#Version}
VersionInfoProductTextVersion={#Version}
OutputDir=..\dist
OutputBaseFilename=FLHook-setup
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern

; The folder has to exist already, and Code checks it
DefaultDirName={code:FindServer}
AppendDefaultDirName=no
DirExistsWarning=no
DisableDirPage=no
DisableProgramGroupPage=yes

; FLHook is a part of the server, not a program of its own. The guide tells how to remove it.
Uninstallable=no

; Code asks to close the server. Windows can't do that, because FLWatcher would start it again.
CloseApplications=no

; After the backup, the server has no FLHook until everything is installed
AllowCancelDuringInstall=no

; With /CURRENTUSER, no rights of an administrator are necessary, if the user can write to the folder
PrivilegesRequiredOverridesAllowed=commandline

[Messages]
WizardSelectDir=Where Is the Server?
SelectDirDesc=FLHook becomes a part of a server that is already there.
SelectDirLabel3=Setup installs FLHook and all plugins into this folder.
SelectDirBrowseLabel=Choose the folder of Freelancer, or the folder EXE in it. Then click Next.
ReadyLabel1=Setup is ready to install [name].
FinishedHeadingLabel=[name] Is Installed
FinishedLabelNoIcons=FLHook is installed. From now on, start the server with FLWatcher.exe in the folder EXE.%n%nAt first, only the plugins that fit every server are switched on. The window of FLHook has a list of all.

[Files]
Source: "{#Release}\FLHook.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Release}\FLWatcher.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Release}\plugins\*.dll"; DestDir: "{app}\plugins"; Flags: ignoreversion
; The characters for the plugin Character Restarts. Those that are already there stay, because they are settings.
Source: "{#Release}\config\restarts\*.fl"; DestDir: "{app}\config\restarts"; Flags: onlyifdoesntexist
Source: "{#Redistributable}"; DestDir: "{tmp}"; DestName: "vc_redist.x86.exe"; Flags: deleteafterinstall; Check: NeedsRuntime

[Run]
Filename: "{app}\FLWatcher.exe"; WorkingDir: "{app}"; Description: "Start the server now, with FLWatcher"; Flags: postinstall nowait skipifsilent unchecked
Filename: "https://github.com/FLHDE/FLHook/blob/v{#Version}/docs/installation.md#the-next-step"; Description: "Read how to go on"; Flags: postinstall shellexec nowait skipifsilent

[Code]
const
	PATCH_VERSION = '1.0.1254.11'; // of the files of the server in the 1.1 patch
	WRITE_ACCESS = $40000000;
	SHARE_ALL = 7;
	OPEN_EXISTING = 3;
	INVALID_HANDLE = $FFFFFFFF;
	ERROR_SHARING_VIOLATION = 32;

var
	OldFilesPage: TOutputMsgWizardPage;
	Backup: String; // the folder for what was there before, or empty

function CreateFile(Name: String; Access, Share, Security, Creation, Flags, Template: Cardinal): THandle;
external 'CreateFileW@kernel32.dll stdcall';

function CloseHandle(Handle: THandle): Boolean;
external 'CloseHandle@kernel32.dll stdcall';

{ Finds the folder EXE, if somebody has chosen the folder of the game. }
function GetExeFolder(Folder: String): String;
begin
	Result := RemoveBackslashUnlessRoot(Folder);
	if not FileExists(AddBackslash(Result) + 'FLServer.exe') and FileExists(AddBackslash(Result) + 'EXE\FLServer.exe') then
		Result := AddBackslash(Result) + 'EXE';
end;

{ Suggests a folder: the one of this program, or the one where Freelancer or its HD Edition is installed. }
function FindServer(Param: String): String;
var
	Folder: String;
begin
	Result := GetExeFolder(ExpandConstant('{src}'));
	if FileExists(AddBackslash(Result) + 'FLServer.exe') then
		exit;

	if RegQueryStringValue(HKLM32, 'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\{F40FDCDA-3A45-4CC3-9FDA-167EE480A1E0}_is1', 'InstallLocation', Folder)
		and DirExists(Folder) then
		Result := GetExeFolder(Folder)
	else if RegQueryStringValue(HKLM32, 'SOFTWARE\Microsoft\Microsoft Games\Freelancer\1.0', 'AppPath', Folder) and DirExists(Folder) then
		Result := GetExeFolder(Folder)
	else
		Result := ExpandConstant('{commonpf32}\Microsoft Games\Freelancer\EXE');
end;

{ Checks whether a program is running. Windows doesn't let anybody write to its file then. }
function IsRunning(Name: String): Boolean;
var
	Handle: THandle;
begin
	Handle := CreateFile(Name, WRITE_ACCESS, SHARE_ALL, 0, OPEN_EXISTING, 0, 0);
	Result := (Handle = INVALID_HANDLE) and (DLLGetLastError = ERROR_SHARING_VIOLATION);
	if Handle <> INVALID_HANDLE then
		CloseHandle(Handle);
end;

{ Finds out why FLHook can't be installed into a folder. The result is empty if it can. }
function GetProblem(Folder: String): String;
var
	Files: TArrayOfString;
	Version: String;
	I: Integer;
begin
	Folder := AddBackslash(Folder);
	Result := '';
	if not FileExists(Folder + 'FLServer.exe') then
	begin
		Result := 'There is no server of Freelancer in this folder. Choose the folder with FLServer.exe, for example C:\Server\EXE.';
		exit;
	end;

	Files := ['FLServer.exe', 'Server.dll', 'Common.dll', 'dacomsrv.ini'];
	for I := 0 to GetArrayLength(Files) - 1 do
	begin
		if not FileExists(Folder + Files[I]) then
		begin
			Result := 'This server is not complete, ' + Files[I] + ' is missing. Install Freelancer again, or choose another folder.';
			exit;
		end;
		if (ExtractFileExt(Files[I]) <> '.ini') and (not GetVersionNumbersString(Folder + Files[I], Version) or (Version <> PATCH_VERSION)) then
		begin
			if Version = '' then
				Version := 'no version';
			Result := 'FLHook needs Freelancer with the 1.1 patch. ' + Files[I] + ' should have the version ' + PATCH_VERSION + ', but it has ' + Version + '.'
				+ #13#10#13#10 + 'Install the patch first. Freelancer: HD Edition already has it.';
			exit;
		end;
	end;

	if IsRunning(Folder + 'FLWatcher.exe') then
		Result := 'FLWatcher is running. Close it first, and then shut down the server.'
	else if IsRunning(Folder + 'FLServer.exe') then
		Result := 'The server is running. Shut it down first.';
end;

{ Checks whether an earlier version of FLHook: HD Edition is installed, whose settings fit. FLHook 4.0 and older have no version in their file. }
function FitSettings: Boolean;
var
	Version: String;
begin
	Result := GetVersionNumbersString(AddBackslash(WizardDirValue) + 'FLHook.dll', Version);
end;

{ Lists what FLHook has in the folder of the server, without the logs. }
function GetOldFiles(Settings: Boolean): TArrayOfString;
var
	Names: TArrayOfString;
	I: Integer;
begin
	if Settings then
		Names := ['FLHook.json', 'config']
	else
		Names := ['FLHook.dll', 'FLWatcher.exe', 'plugins'];
	Result := [];
	for I := 0 to GetArrayLength(Names) - 1 do
		if FileOrDirExists(AddBackslash(WizardDirValue) + Names[I]) then
		begin
			SetArrayLength(Result, GetArrayLength(Result) + 1);
			Result[GetArrayLength(Result) - 1] := Names[I];
		end;
end;

function HasOldFiles: Boolean;
begin
	Result := GetArrayLength(GetOldFiles(False)) + GetArrayLength(GetOldFiles(True)) > 0;
end;

{ Finds a name for the backup that is still free. }
function GetBackupFolder: String;
var
	Name: String;
	Number: Integer;
begin
	Name := AddBackslash(WizardDirValue) + 'FLHook backup ' + GetDateTimeString('yyyy-mm-dd', '-', #0);
	Result := Name;
	Number := 2;
	while FileOrDirExists(Result) do
	begin
		Result := Name + ' (' + IntToStr(Number) + ')';
		Number := Number + 1;
	end;
end;

{ Copies a file, or a folder with everything in it. }
function CopyAll(Source, Target: String): Boolean;
var
	Found: TFindRec;
begin
	if not DirExists(Source) then
	begin
		Result := CopyFile(Source, Target, True);
		exit;
	end;

	Result := ForceDirectories(Target);
	if Result and FindFirst(Source + '\*', Found) then
	try
		repeat
			if (Found.Name <> '.') and (Found.Name <> '..') then
				Result := CopyAll(Source + '\' + Found.Name, Target + '\' + Found.Name);
		until not Result or not FindNext(Found);
	finally
		FindClose(Found);
	end;
end;

{ Moves files into the backup. If one of them can't be moved, all of them stay where they were, and the result is its name. }
function MoveToBackup(Names: TArrayOfString): String;
var
	Source, Target: String;
	I: Integer;
begin
	Source := AddBackslash(WizardDirValue);
	Target := AddBackslash(Backup);
	Result := '';
	for I := 0 to GetArrayLength(Names) - 1 do
		if not RenameFile(Source + Names[I], Target + Names[I]) then
		begin
			Result := Names[I];
			break;
		end;
	if Result <> '' then
		for I := I - 1 downto 0 do
			if not RenameFile(Target + Names[I], Source + Names[I]) then
				Result := Result + #13#10 + Target + Names[I] + ' has to be moved back into the folder of the server';
end;

{ Puts everything that FLHook has in the folder of the server into the backup. Settings that fit are only copied. The result is empty if this has worked. }
function MakeBackup: String;
var
	Moved, Settings: TArrayOfString;
	Problem: String;
	I, Count: Integer;
begin
	Result := '';
	Moved := GetOldFiles(False);
	Settings := GetOldFiles(True);
	Count := GetArrayLength(Moved) + GetArrayLength(Settings);
	Problem := '';
	if not ForceDirectories(Backup) then
		Problem := Backup;

	for I := 0 to GetArrayLength(Settings) - 1 do
		if Problem = '' then
			if FitSettings then
			begin
				if not CopyAll(AddBackslash(WizardDirValue) + Settings[I], AddBackslash(Backup) + Settings[I]) then
					Problem := Settings[I];
			end
			else
			begin
				SetArrayLength(Moved, GetArrayLength(Moved) + 1);
				Moved[GetArrayLength(Moved) - 1] := Settings[I];
			end;

	if Problem = '' then
		Problem := MoveToBackup(Moved);
	if Problem = '' then
		exit;

	Result := 'The backup of the old FLHook is not possible, so nothing was installed. The problem is: ' + Problem + #13#10#13#10
		+ 'Close all programs and windows that use it, and try it again.';
	if GetArrayLength(GetOldFiles(False)) + GetArrayLength(GetOldFiles(True)) = Count then
		DelTree(Backup, True, True, True); // only has copies, because everything is where it was
end;

function GetRedistributableVersion: Int64;
begin
	StrToVersion('{#GetVersionNumbersString(Redistributable)}', Result);
end;

{ Checks whether the Visual C++ Redistributable is missing, or older than what FLHook was compiled with. }
function NeedsRuntime: Boolean;
var
	Installed, Major, Minor, Build: Cardinal;
	Key: String;
begin
	Key := 'SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\X86';
	Result := not RegQueryDWordValue(HKLM32, Key, 'Installed', Installed) or (Installed = 0) or not RegQueryDWordValue(HKLM32, Key, 'Major', Major)
		or not RegQueryDWordValue(HKLM32, Key, 'Minor', Minor) or not RegQueryDWordValue(HKLM32, Key, 'Bld', Build)
		or (ComparePackedVersion(PackVersionComponents(Major, Minor, Build, 0), GetRedistributableVersion) < 0);
end;

procedure InstallRuntime;
var
	Code: Integer;
begin
	if not NeedsRuntime then
		exit;
	WizardForm.StatusLabel.Caption := 'Installing the Visual C++ Redistributable...';
	// Windows asks for the rights of an administrator, if this program doesn't have them
	ShellExec('', ExpandConstant('{tmp}\vc_redist.x86.exe'), '/install /quiet /norestart', '', SW_SHOWNORMAL, ewWaitUntilTerminated, Code);
	if NeedsRuntime then
		SuppressibleMsgBox('The Visual C++ Redistributable could not be installed. Without it, the server can''t load FLHook. Install it yourself:' + #13#10#13#10
			+ 'https://aka.ms/vc14/vc_redist.x86.exe', mbError, MB_OK, IDOK);
end;

{ FLWatcher knows how to add FLHook to the libraries that the server loads. }
procedure AddFLHook;
var
	Code: Integer;
begin
	if not Exec(ExpandConstant('{app}\FLWatcher.exe'), '--add-flhook', ExpandConstant('{app}'), SW_HIDE, ewWaitUntilTerminated, Code) or (Code <> 0) then
		SuppressibleMsgBox('The server does not load FLHook yet. Open dacomsrv.ini in the folder EXE, and add this line at the end of the section [Libraries]:'
			+ #13#10#13#10 + 'FLHook.dll', mbError, MB_OK, IDOK);
end;

{ What follows is called by Setup. }

procedure InitializeWizard;
begin
	OldFilesPage := CreateOutputMsgPage(wpSelectDir, 'FLHook Is Already There', 'This server already has FLHook. Setup replaces it, and keeps a backup.', '');
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
	Result := (PageID = OldFilesPage.ID) and not HasOldFiles;
end;

function NextButtonClick(PageID: Integer): Boolean;
var
	Problem: String;
begin
	Result := True;
	if PageID <> wpSelectDir then
		exit;

	WizardForm.DirEdit.Text := GetExeFolder(WizardDirValue);
	Problem := GetProblem(WizardDirValue);
	if Problem <> '' then
	begin
		SuppressibleMsgBox(Problem, mbError, MB_OK, IDOK);
		Result := False;
	end
	else if (Pos(Lowercase(ExpandConstant('{commonpf32}\')), Lowercase(WizardDirValue)) = 1) then
		Result := SuppressibleMsgBox('Windows protects this folder, so FLHook can only save its settings if you always start the server as an administrator.'
			+ #13#10#13#10 + 'It is easier to copy the game to another folder first, for example C:\Server. Do you want to go on anyway?', mbConfirmation, MB_YESNO, IDYES) = IDYES;
end;

procedure CurPageChanged(PageID: Integer);
var
	Text: String;
begin
	if PageID <> OldFilesPage.ID then
		exit;

	Text := 'Everything that belongs to it goes into this folder:' + #13#10#13#10 + GetBackupFolder + #13#10#13#10;
	if FitSettings then
		Text := Text + 'Your settings stay as they are. The backup has a copy of them.'
	else
		Text := Text + 'This is an older FLHook, whose settings don''t fit. The new one starts with its default settings, so you have to set it up again. '
			+ 'The old settings are in the backup.';
	Text := Text + #13#10#13#10 + 'Plugins by others are only in the backup afterwards. Copy them back if they were made for FLHook HDE {#Version}.' + #13#10#13#10
		+ 'The accounts and characters of the players are not changed.';
	OldFilesPage.MsgLabel.Caption := Text;
	OldFilesPage.MsgLabel.AdjustHeight;
end;

function UpdateReadyMemo(Space, NewLine, MemoUserInfoInfo, MemoDirInfo, MemoTypeInfo, MemoComponentsInfo, MemoGroupInfo, MemoTasksInfo: String): String;
begin
	Result := 'Folder of the server:' + NewLine + Space + WizardDirValue + NewLine;
	if HasOldFiles then
		Result := Result + NewLine + 'Backup of the old FLHook:' + NewLine + Space + GetBackupFolder + NewLine;
	Result := Result + NewLine + 'Settings:' + NewLine + Space;
	if FitSettings then
		Result := Result + 'Stay as they are' + NewLine
	else
		Result := Result + 'Defaults' + NewLine;
	if NeedsRuntime then
		Result := Result + NewLine + 'Also installs:' + NewLine + Space + 'Visual C++ Redistributable (x86)' + NewLine;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
	Result := GetProblem(WizardDirValue); // somebody could have started the server in the meantime
	Backup := '';
	if (Result = '') and HasOldFiles then
	begin
		Backup := GetBackupFolder;
		Result := MakeBackup;
	end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
	if CurStep = ssPostInstall then
	begin
		InstallRuntime;
		AddFLHook;
	end;
end;

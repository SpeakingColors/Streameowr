-- Compiled into "Uninstall Streameowr.app" by the release workflow (osacompile). Installed to /Applications by the .pkg.
-- Removes everything the installer put on the Mac. Saved scenes and settings are kept unless you choose to delete them.
set productName to "Streameowr"
set dataDir to (POSIX path of (path to application support folder from user domain)) & "Studio 87/" & productName
display dialog "Remove " & productName & " from this Mac?" & return & return & "This deletes the app, the manual and this uninstaller." buttons {"Cancel", "Remove"} default button "Cancel" with icon caution
set keepData to true
tell application "System Events" to set hasData to (exists folder dataDir)
if hasData then
	set r to display dialog "Also delete your saved scenes and settings?" & return & return & dataDir buttons {"Keep them", "Delete them"} default button "Keep them" with icon caution
	if button returned of r is "Delete them" then set keepData to false
end if
set cmds to "rm -rf '/Applications/" & productName & ".app' '/Library/Application Support/Studio 87/" & productName & "' '/Applications/Uninstall " & productName & ".app'; "
set cmds to cmds & "rmdir '/Library/Application Support/Studio 87' 2>/dev/null; for p in $(pkgutil --pkgs | grep '^music.studio87.streameowr'); do pkgutil --forget $p; done"
do shell script cmds with administrator privileges
if keepData is false then
	do shell script "rm -rf " & quoted form of dataDir
end if
set doneMsg to productName & " was removed."
if keepData then set doneMsg to doneMsg & return & "Your saved scenes and settings were kept."
display dialog doneMsg buttons {"OK"} default button "OK"

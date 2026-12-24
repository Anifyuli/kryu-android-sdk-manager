# fish completion for kryu (Kryu: SDK Manager for Android)

function __kryu_avds
    set -l dir $ANDROID_AVD_HOME
    if test -z "$dir"
        set -l home $ANDROID_USER_HOME
        test -z "$home"; and set home $HOME/.android
        set dir $home/avd
    end
    for f in $dir/*.ini
        basename $f .ini
    end
end

function __kryu_serials
    adb devices 2>/dev/null | awk 'NR > 1 && $2 == "device" { print $1 }'
end

# Positional words typed so far (options and their values skipped).
function __kryu_pos
    set -l pos
    set -l skip 0
    for w in (commandline -opc)[2..-1]
        if test $skip -eq 1
            set skip 0
            continue
        end
        switch $w
            case -s --serial --image --device --host --port --key
                set skip 1
            case '-*'
            case '*'
                set -a pos $w
        end
    end
    printf '%s\n' $pos
end

# True when the positional words so far are exactly $argv.
function __kryu_args
    test "$(__kryu_pos)" = "$(printf '%s\n' $argv)"
end

# True when the positional words so far start with $argv.
function __kryu_under
    set -l pos (__kryu_pos)
    set -l n (count $argv)
    test (count $pos) -ge $n; or return 1
    test "$pos[1..$n]" = "$argv"
end

complete -c kryu -f
complete -c kryu -s h -l help -d 'Show help'
complete -c kryu -s V -l version -d 'Show version'
complete -c kryu -l json -d 'Print lists as JSON'
complete -c kryu -s v -l verbose -d 'Show debug messages'
complete -c kryu -s s -l serial -x -a '(__kryu_serials)' -d 'Device to use'

complete -c kryu -n '__kryu_args' -a sdk -d 'SDK packages'
complete -c kryu -n '__kryu_args' -a avd -d 'Virtual devices'
complete -c kryu -n '__kryu_args' -a devices -d 'Phones and emulators'
complete -c kryu -n '__kryu_args' -a java -d 'Java for the SDK tools'
complete -c kryu -n '__kryu_args' -a mcp -d 'MCP server for AI agents'
complete -c kryu -n '__kryu_under mcp' -l http -d 'Serve over HTTP instead of stdio'
complete -c kryu -n '__kryu_under mcp' -l host -x -d 'HTTP bind address'
complete -c kryu -n '__kryu_under mcp' -l port -x -d 'HTTP port'
complete -c kryu -n '__kryu_under mcp' -l key -x -d 'API key'
complete -c kryu -n '__kryu_args java' -a install -d "Download or update Kryu's Java (JBR)"
complete -c kryu -n '__kryu_args java' -a use -d 'Choose the Java for the SDK tools'
complete -c kryu -n '__kryu_args java use' -a kryu -d "Kryu's JBR"
complete -c kryu -n '__kryu_args java use' -a system -d "The system's Java"
complete -c kryu -n '__kryu_args java use' -a custom -d 'Java Home from Settings'

complete -c kryu -n '__kryu_args sdk' -a list -d 'Installed packages'
complete -c kryu -n '__kryu_args sdk' -a install -d 'Install packages'
complete -c kryu -n '__kryu_args sdk' -a uninstall -d 'Remove packages'
complete -c kryu -n '__kryu_args sdk' -a update -d 'Update installed packages'
complete -c kryu -n '__kryu_args sdk' -a licenses -d 'Accept SDK licenses'
complete -c kryu -n '__kryu_args sdk' -a setup -d 'Download the command-line tools'
complete -c kryu -n '__kryu_args sdk' -a starter -d 'Set up what an app needs, with a first emulator'
complete -c kryu -n '__kryu_under sdk starter' -s y -l yes -d "Don't ask"
complete -c kryu -n '__kryu_under sdk starter' -l no-emulator -d 'Skip the emulator and system image'
complete -c kryu -n '__kryu_under avd start' -l headless -d 'No emulator window'
complete -c kryu -n '__kryu_under sdk list' -l available -d 'Packages not installed'
complete -c kryu -n '__kryu_under sdk list' -l updates -d 'Updates only'

complete -c kryu -n '__kryu_args avd' -a list -d 'Virtual devices and status'
complete -c kryu -n '__kryu_args avd' -a images -d 'System images'
complete -c kryu -n '__kryu_args avd' -a profiles -d 'Hardware profiles'
complete -c kryu -n '__kryu_args avd' -a create -d 'Create a virtual device'
complete -c kryu -n '__kryu_args avd' -a start -d 'Start an emulator'
complete -c kryu -n '__kryu_args avd' -a stop -d 'Stop an emulator'
complete -c kryu -n '__kryu_args avd' -a delete -d 'Delete a virtual device'
complete -c kryu -n '__kryu_args avd start; or __kryu_args avd stop; or __kryu_args avd delete' -a '(__kryu_avds)'
complete -c kryu -n '__kryu_under avd create' -l image -x -d 'System image path'
complete -c kryu -n '__kryu_under avd create' -l device -x -d 'Hardware profile id'

for g in devices device
    complete -c kryu -n "__kryu_args $g" -a list -d 'Connected devices'
    complete -c kryu -n "__kryu_args $g" -a connect -d 'Connect over Wi-Fi'
    complete -c kryu -n "__kryu_args $g" -a pair -d 'Pair with a code'
    complete -c kryu -n "__kryu_args $g" -a disconnect -d 'Disconnect a device'
    complete -c kryu -n "__kryu_args $g" -a install -d 'Install an APK'
    complete -c kryu -n "__kryu_args $g" -a screenshot -d 'Save a screenshot'
    complete -c kryu -n "__kryu_args $g" -a reboot -d 'Reboot'
    complete -c kryu -n "__kryu_args $g disconnect" -a '(__kryu_serials)'
    complete -c kryu -n "__kryu_args $g install" -F -a '(__fish_complete_suffix .apk)'
    complete -c kryu -n "__kryu_args $g reboot" -a 'recovery bootloader'
end

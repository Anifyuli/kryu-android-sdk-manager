# PowerShell completion for kryu (Kryu: SDK Manager for Android).
# Load it from your profile:  . "C:\Program Files\Kryu\completions\kryu.ps1"

Register-ArgumentCompleter -Native -CommandName kryu, kryu.exe -ScriptBlock {
    param($wordToComplete, $commandAst, $cursorPosition)

    # Positional words before the one being completed (options skipped).
    $pos = @()
    # The word under the cursor ends at the cursor, so it is left out.
    $words = @($commandAst.CommandElements | Select-Object -Skip 1 |
        Where-Object { $_.Extent.EndOffset -lt $cursorPosition } |
        ForEach-Object { $_.Extent.Text })
    $prev = if ($words.Count) { $words[-1] } else { '' }
    for ($i = 0; $i -lt $words.Count; $i++) {
        $w = $words[$i]
        if ($w -in '-s', '--serial', '--image', '--device', '--host', '--port', '--key') { $i++; continue }
        if ($w -notlike '-*') { $pos += $w }
    }

    $avds = {
        $home_ = if ($env:ANDROID_USER_HOME) { $env:ANDROID_USER_HOME } else { Join-Path $HOME '.android' }
        $dir = if ($env:ANDROID_AVD_HOME) { $env:ANDROID_AVD_HOME } else { Join-Path $home_ 'avd' }
        Get-ChildItem -Path $dir -Filter *.ini -ErrorAction SilentlyContinue | ForEach-Object { $_.BaseName }
    }
    $serials = {
        adb devices 2>$null | Select-Object -Skip 1 | ForEach-Object {
            $f = $_ -split '\s+'
            if ($f.Count -ge 2 -and $f[1] -eq 'device') { $f[0] }
        }
    }

    $candidates = @()
    if ($prev -in '-s', '--serial') {
        $candidates = & $serials
    } elseif ($prev -in '--image', '--device', '--host', '--port', '--key') {
        return
    } elseif ($wordToComplete -like '-*') {
        $candidates = '--help', '--version', '-V', '--json', '--verbose', '-v', '-s', '--serial'
        $key = ($pos | Select-Object -First 2) -join ' '
        if ($key -eq 'sdk list') { $candidates += '--available', '--updates' }
        if ($key -eq 'sdk starter') { $candidates += '--yes', '-y', '--no-emulator' }
        if ($key -eq 'avd start') { $candidates += '--headless' }
        if ($key -eq 'avd create') { $candidates += '--image', '--device' }
        if ($pos[0] -eq 'mcp') { $candidates += '--http', '--host', '--port', '--key' }
    } elseif ($pos.Count -eq 0) {
        $candidates = 'sdk', 'avd', 'devices', 'java', 'mcp'
    } elseif ($pos.Count -eq 1) {
        $candidates = switch ($pos[0]) {
            'sdk' { 'list', 'install', 'uninstall', 'update', 'licenses', 'setup', 'starter' }
            'avd' { 'list', 'images', 'profiles', 'create', 'start', 'stop', 'delete' }
            { $_ -in 'devices', 'device' } { 'list', 'connect', 'pair', 'disconnect', 'install', 'screenshot', 'reboot' }
            'java' { 'install', 'use' }
        }
    } elseif ($pos.Count -eq 2) {
        $group = if ($pos[0] -eq 'device') { 'devices' } else { $pos[0] }
        switch ("$group $($pos[1])") {
            { $_ -in 'avd start', 'avd stop', 'avd delete' } { $candidates = & $avds }
            'devices disconnect' { $candidates = & $serials }
            'devices reboot' { $candidates = 'recovery', 'bootloader' }
            'java use' { $candidates = 'kryu', 'system', 'custom' }
            'devices install' {
                Get-ChildItem -Path "$wordToComplete*" -ErrorAction SilentlyContinue |
                    Where-Object { $_.PSIsContainer -or $_.Extension -eq '.apk' } |
                    ForEach-Object { [System.Management.Automation.CompletionResult]::new($_.Name, $_.Name, 'ProviderItem', $_.FullName) }
                return
            }
        }
    }
    $candidates | Where-Object { $_ -like "$wordToComplete*" } |
        ForEach-Object { [System.Management.Automation.CompletionResult]::new($_, $_, 'ParameterValue', $_) }
}

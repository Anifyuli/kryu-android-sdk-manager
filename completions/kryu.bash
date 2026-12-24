# bash completion for kryu (Kryu: SDK Manager for Android)

_kryu_avds()
{
    local dir=${ANDROID_AVD_HOME:-${ANDROID_USER_HOME:-$HOME/.android}/avd} f
    for f in "$dir"/*.ini; do
        [[ -e $f ]] && f=${f##*/} && printf '%s\n' "${f%.ini}"
    done
}

_kryu_serials()
{
    adb devices 2>/dev/null | awk 'NR > 1 && $2 == "device" { print $1 }'
}

_kryu()
{
    local cur prev words cword
    _init_completion 2>/dev/null || {
        cur=${COMP_WORDS[COMP_CWORD]}
        prev=${COMP_WORDS[COMP_CWORD-1]}
        words=("${COMP_WORDS[@]}")
        cword=$COMP_CWORD
    }

    case $prev in
        -s|--serial) COMPREPLY=($(compgen -W "$(_kryu_serials)" -- "$cur")); return ;;
        --image|--device|--host|--port|--key) return ;;
    esac

    # Positional words, skipping options and their values.
    local -a pos=()
    local i w
    for ((i = 1; i < cword; i++)); do
        w=${words[i]}
        case $w in
            -s|--serial|--image|--device|--host|--port|--key) ((i++)) ;;
            -*) ;;
            *) pos+=("$w") ;;
        esac
    done

    if [[ $cur == -* ]]; then
        local opts="--help --version -V --json --verbose -v -s --serial"
        case "${pos[0]} ${pos[1]}" in
            "sdk list") opts+=" --available --updates" ;;
            "sdk starter") opts+=" --yes -y --no-emulator" ;;
            "avd create") opts+=" --image --device" ;;
            "avd start") opts+=" --headless" ;;
            "mcp ") opts+=" --http --host --port --key" ;;
        esac
        COMPREPLY=($(compgen -W "$opts" -- "$cur"))
        return
    fi

    case ${#pos[@]} in
        0) COMPREPLY=($(compgen -W "sdk avd devices java mcp" -- "$cur")) ;;
        1)
            case ${pos[0]} in
                sdk) COMPREPLY=($(compgen -W "list install uninstall update licenses setup starter" -- "$cur")) ;;
                avd) COMPREPLY=($(compgen -W "list images profiles create start stop delete" -- "$cur")) ;;
                devices|device) COMPREPLY=($(compgen -W "list connect pair disconnect install screenshot reboot" -- "$cur")) ;;
                java) COMPREPLY=($(compgen -W "install use" -- "$cur")) ;;
            esac ;;
        *)
            case "${pos[0]} ${pos[1]}" in
                "avd start"|"avd stop"|"avd delete")
                    [[ ${#pos[@]} -eq 2 ]] && COMPREPLY=($(compgen -W "$(_kryu_avds)" -- "$cur")) ;;
                "devices disconnect"|"device disconnect")
                    [[ ${#pos[@]} -eq 2 ]] && COMPREPLY=($(compgen -W "$(_kryu_serials)" -- "$cur")) ;;
                "devices install"|"device install")
                    [[ ${#pos[@]} -eq 2 ]] && { compopt -o filenames 2>/dev/null; COMPREPLY=($(compgen -f -X '!*.apk' -- "$cur") $(compgen -d -- "$cur")); } ;;
                "devices reboot"|"device reboot")
                    [[ ${#pos[@]} -eq 2 ]] && COMPREPLY=($(compgen -W "recovery bootloader" -- "$cur")) ;;
                "java use")
                    [[ ${#pos[@]} -eq 2 ]] && COMPREPLY=($(compgen -W "kryu system custom" -- "$cur")) ;;
            esac ;;
    esac
}

complete -F _kryu kryu

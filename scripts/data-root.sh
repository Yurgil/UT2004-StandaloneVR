#!/usr/bin/env bash
# Source from Bash with "source scripts/data-root.sh || exit 1".
ut2004_check_installation() {
    local volume=/Volumes/StandaloneVRProjects
    local root="$volume/unreal-tournament-2004/UT2004"
    local item link

    if [[ -n ${UT2004_DATA_ROOT:-} && $UT2004_DATA_ROOT != "$root" ]]; then
        printf 'Недопустимый UT2004_DATA_ROOT. Единственный путь — %s\n' "$root" >&2
        return 1
    fi
    if [[ ! -d "$root" || $(cd "$root" && pwd -P) != "$root" ||
          $(stat -f %d "$volume") == "$(stat -f %d /Volumes)" ||
          $(stat -f %d "$root") != "$(stat -f %d "$volume")" ]]; then
        printf 'Проверьте подключение KINGSTON и каталог %s\n' "$root" >&2
        return 1
    fi
    link=$(find "$root" -type l -print -quit) || return 1
    if [[ -n $link ]]; then
        printf 'Ссылка внутри установки UT2004 — %s\n' "$link" >&2
        return 1
    fi
    for item in System/Engine.u 'Maps/*.ut2' 'Textures/*.utx'; do
        if [[ -z $(find "$root/${item%/*}" -maxdepth 1 -type f -iname "${item##*/}" -size +0c -print -quit 2>/dev/null) ]]; then
            printf 'Нет игровых данных — требуется %s/%s\n' "$root" "$item" >&2
            return 1
        fi
    done
    export UT2004_DATA_ROOT="$root"
}

ut2004_check_installation || { return 1 2>/dev/null || exit 1; }
unset -f ut2004_check_installation
if [[ ${BASH_SOURCE[0]} == "$0" ]]; then
    printf '%s\n' "$UT2004_DATA_ROOT"
fi

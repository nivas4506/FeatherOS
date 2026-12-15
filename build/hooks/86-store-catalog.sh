# Pre-seeds Debian DEP-11 AppStream metadata and Flathub AppStream data into the
# ISO so the FeatherOS Store opens populated immediately (including offline) on
# live boot and first-boot installed accounts.

set -eu

# 1. Refresh Debian AppStream (DEP-11 YAML + 64x64/128x128 icons) using the
#    target's own /etc/apt/sources.list.d/*.sources (skipping build /work/repo).
apt-get -o Dir::Etc::sourcelist=/dev/null \
    -o Dir::Etc::sourceparts=/etc/apt/sources.list.d \
    update -qq || true

install -d /var/lib/swcatalog/yaml /var/lib/swcatalog/icons

for yml in /var/lib/apt/lists/*_dep11_Components-*.yml.gz /var/lib/apt/lists/*_dep11_Components-*.yml.xz; do
    [ -e "$yml" ] || continue
    target="/var/lib/swcatalog/yaml/$(basename "$yml")"
    rm -f "$target"
    cp -fL "$yml" "$target"
done

find /var/lib/swcatalog/yaml -xtype l -delete || true

# Preserve DEP-11 icon tarballs in /var/lib/swcatalog/icons before 90-cleanup.sh
# removes /var/lib/apt/lists/*.
for tarf in /var/lib/apt/lists/*_dep11_icons-*.tar.gz /var/lib/apt/lists/*_dep11_icons-*.tar.xz; do
    [ -e "$tarf" ] || continue
    base=$(basename "$tarf")
    # e.g. deb.debian.org_debian_dists_trixie_main_dep11_icons-64x64.tar.gz
    size=${base##*icons-}
    size=${size%.tar.*}
    origin_part=${base%%_dep11_icons-*}
    suit_comp=$(printf '%s' "$origin_part" | sed -n 's/.*_dists_\(.*\)/\1/p')
    suit_comp=${suit_comp:-trixie_main}
    icon_origin="debian-${suit_comp//_/-}"
    dest="/var/lib/swcatalog/icons/${icon_origin}/${size}"
    mkdir -p "$dest"
    tar -xf "$tarf" -C "$dest" 2>/dev/null || true
done

if command -v appstreamcli >/dev/null 2>&1; then
    appstreamcli refresh --force || true
fi

# 2. Pre-seed per-user Flathub remote + AppStream metadata for new accounts
#    (/etc/skel) and the live session user (/home/live).
if command -v flatpak >/dev/null 2>&1; then
    install -d /etc/skel/.local/share/flatpak
    env HOME=/etc/skel XDG_DATA_HOME=/etc/skel/.local/share \
        flatpak remote-add --user --if-not-exists \
        flathub https://dl.flathub.org/repo/flathub.flatpakrepo || true
    env HOME=/etc/skel XDG_DATA_HOME=/etc/skel/.local/share \
        flatpak update --user --appstream -y flathub || true

    if [ -d /etc/skel/.local/share/flatpak/appstream/flathub ] && id -u live >/dev/null 2>&1; then
        install -d -o live -g live /home/live/.local/share
        rm -rf /home/live/.local/share/flatpak
        cp -a /etc/skel/.local/share/flatpak /home/live/.local/share/flatpak
        chown -R live:live /home/live/.local
    fi
fi

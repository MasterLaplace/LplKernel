#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat <<'EOT'
Usage: tools/attach-images.sh <tag> <image>...

Attaches the images to the GitHub release of <tag> and says how to try them at the top of its notes.
Run it with gh signed in, on the commit <tag> names. Run again, it only replaces the images.

Exit status: 0 when attached, 1 when refused, 2 on a usage error.
EOT
}

case "${1:-}" in
    -h | --help) usage; exit 0 ;;
    '' | -*) usage >&2; exit 2 ;;
esac
tag="$1"
shift
[ $# -ge 1 ] || { usage >&2; exit 2; }

readonly HEADING='### Try it on a PC'

git fetch --quiet origin "refs/tags/$tag:refs/tags/$tag"
tagged="$(git rev-parse "$tag^{commit}")"
here="$(git rev-parse HEAD)"
if [ "$tagged" != "$here" ]; then
    echo "refused: $tag names $tagged, and this checkout is at $here" >&2
    exit 1
fi

work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
mkdir "$work/images"
for image in "$@"; do
    [ -s "$image" ] || { echo "$image: no such file, or an empty one" >&2; exit 1; }
    name="$(basename "$image" .iso)"
    cp "$image" "$work/images/$name-$tag.iso"
done
gh release upload "$tag" "$work"/images/*.iso --clobber

gh release view "$tag" --json body --jq .body | tr -d '\r' > "$work/notes.md"
if ! grep -qxF "$HEADING" "$work/notes.md"; then
    readonly REPOSITORY=https://github.com/MasterLaplace/LplKernel
    cat - "$work/notes.md" <(printf '\n</details>\n') > "$work/with-images.md" <<EOT
$HEADING

**[Download lpl-client-$tag.iso]($REPOSITORY/releases/download/$tag/lpl-client-$tag.iso)**, write it to a USB stick and start a PC from it, at your own risk: [how]($REPOSITORY/blob/$tag/README.md#try-it-on-a-pc).

<sub>\`lpl-server\` runs the engine without a screen. Both start through GRUB, under the GPL version 3 ([source](https://launchpad.net/ubuntu/+source/grub2)).</sub>

<details><summary>What changed</summary>

EOT
    gh release edit "$tag" --notes-file "$work/with-images.md"
fi
echo "$tag carries: $(cd "$work/images" && echo *.iso)"

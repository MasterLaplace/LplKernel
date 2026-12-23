#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat <<'EOT'
Usage: tools/attach-images.sh <tag> <image>...

Attaches the release images to the GitHub release of <tag>, each named after its file and the tag,
and adds to its notes what they are for. Run it on the commit <tag> names, with gh signed in. Run
again, it replaces the images and leaves the notes as they are.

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
    echo "refused: $tag names $tagged, these images were built from $here" >&2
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

gh release view "$tag" --json body --jq .body > "$work/notes.md"
if ! grep -qxF "$HEADING" "$work/notes.md"; then
    cat >> "$work/notes.md" <<EOT

$HEADING

The images below start a PC from a USB stick, at your own risk: \`lpl-client\` draws the world,
\`lpl-server\` opens the text console. [How to write one, and what to expect](https://github.com/MasterLaplace/LplKernel/blob/$tag/README.md#try-it-on-a-pc).
EOT
    gh release edit "$tag" --notes-file "$work/notes.md"
fi
echo "$tag carries: $(cd "$work/images" && echo *.iso)"

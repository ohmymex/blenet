#!/bin/sh
# Checks that blenet can be fetched as a Git dependency: builds a throwaway
# consumer package in a temporary directory that depends on blenet at URL,
# then runs `blood pkg lock` and `blood check` there. The repository root is
# both the workspace and the library, and only a fetch from outside proves that
# a consumer still sees the library. Exit 0 means the fetch and check passed.
set -eu

usage() {
    echo "usage: $0 URL (--rev SHA | --tag TAG)" >&2
    exit 2
}

[ "$#" -eq 3 ] || usage
url="$1"
case "$2" in
    --rev) ref_field=rev ;;
    --tag) ref_field=tag ;;
    *) usage ;;
esac
ref="$3"

# URL and ref are written into a Blood string literal, where `"`, `\` and `$`
# would end the string or start an interpolation.
case "$url$ref" in
    *'"'* | *'\'* | *'$'*)
        echo "$0: URL and ref must not contain \", \\ or \$" >&2
        exit 2
        ;;
esac

toolchain="${BLOOD_VERSION:-0.0.28}"
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT

cat > "$dir/package.blood" <<EOF
Package {
    name: "consumer"
    toolchain: "$toolchain"
    caps: [.Net, .Clock, .Random]
    deps: [Dep { name: "blenet", source: .Git { url: "$url", $ref_field: "$ref" }, caps: [.Net, .Clock, .Random] }]
}
EOF

# open_and_service is never run: `blood check` type-checks it, which shows that
# the fetched Host API resolves and that the consumer's caps cover its needs
# (std.sys.Poll comes with .Net).
cat > "$dir/main.blood" <<'EOF'
namespace consumer

pub fn main() -> u8 {
    if blenet.UPSTREAM_COMMIT == "5aa1b68" { 0 } else { 1 }
}

pub fn open_and_service() -> Option<blenet.Event>
    needs { std.sys.Net, std.sys.Poll, std.sys.Clock, std.sys.Random }
    fails { blenet.Error, std.sys.IoError }
{
    let host = blenet.Host.open(std.sys.SocketAddr.localhost(0), blenet.Config { peer_count: 1 })?
    defer { let _ = try host.close() }
    host.service(0)?
}
EOF

cd "$dir"
blood pkg lock
blood check

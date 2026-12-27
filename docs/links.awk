# Points the relative links of a guide that leave the site, such as those to examples/, to GitHub at
# the tag of this version. Doxygen runs this on each guide from the root of the repository, and
# needs the same lines back.
BEGIN {
  while ((getline line < "include/permit/version.h") > 0) {
    if (split(line, part, "\"") == 3 && line ~ /^#define PERMIT_VERSION /) version = part[2]
  }
  if (version == "") {
    print "docs/links.awk: include/permit/version.h names no version" > "/dev/stderr"
    exit 1
  }
}
FNR == 1 { folder = FILENAME ~ /(^|\/)docs\/[^\/]+$/ ? "docs/" : "" }
/^ *```/ { code = !code }
!code {
  rest = $0
  $0 = ""
  while (match(rest, /\]\([^) ]+\)/)) {
    $0 = $0 substr(rest, 1, RSTART + 1) address(substr(rest, RSTART + 2, RLENGTH - 3)) ")"
    rest = substr(rest, RSTART + RLENGTH)
  }
  $0 = $0 rest
}
{ print }

# Returns where a link goes on the site.
function address(link,    path) {
  if (link ~ /^(#|[a-z]+:)/) return link
  path = folder link
  sub(/^docs\/\.\.\//, "", path)
  if (path !~ /^docs\/adding-operations\.md/ &&
      path ~ /^(README|MIGRATION|CHANGELOG|SECURITY|docs\/[a-z-]+)\.md(#|$)/) return link
  return "https://github.com/permitio/permit-cpp/blob/v" version "/" path
}

# Gives each operator without a text the same one, for the API reference. The headers don't repeat
# it for every model. Doxygen runs this on each file, and needs the same lines back.
/^ *(friend )?bool operator[=!]=\(/ && last !~ /^ *\/\/\// {
  sub(/^ */, "&/** Compares the content. */ ")
}
/^ *(friend )?std::ostream& operator<<\(/ && last !~ /^ *\/\/\// {
  sub(/^ */, "&/** Prints the value. Secrets and personal data are `[REDACTED]`. */ ")
}
{
  print
  last = $0
}

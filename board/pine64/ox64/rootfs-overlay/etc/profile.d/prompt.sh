# Colored prompt for interactive shells (serial console and SSH)
case "$-" in
    *i*)
        export PS1="$(printf '\033[1;32m')ox64$(printf '\033[0m'):$(printf '\033[1;36m')\w$(printf '\033[1;32m') # $(printf '\033[0m')"
        ;;
esac

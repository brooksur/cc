_cc_sessions() {
  local -a sessions projects commands
  sessions=(${(f)"$(tmux list-sessions -F '#{session_name}' 2>/dev/null)"})
  projects=(${(f)"$(awk '!/^[[:space:]]*(#|$)/ { print $1 }' "${XDG_CONFIG_HOME:-$HOME/.config}/cc/projects" 2>/dev/null)"})
  commands=(ls new attach restart kill projects help)

  if [[ $words[CURRENT-1] == -p ]]; then
    compadd -X project -a projects
  elif (( CURRENT == 2 )); then
    compadd -X session -a sessions
    compadd -X project -a projects
    compadd -X command -a commands
  else
    case $words[2] in
      attach | a | restart) compadd -X session -a sessions ;;
      kill | k)
        compadd -X session -a sessions
        compadd -- --all
        ;;
      ls | list | projects | help) ;;
      *) _files -/ ;;
    esac
  fi
}

(( $+functions[compdef] )) && compdef _cc_sessions cc

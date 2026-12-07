# cc

Manage Claude Code sessions in tmux. Each session is a tmux session running
`claude --remote-control NAME`, dropping to a shell when claude exits.

## Install

```sh
./install            # symlinks cc into ~/.local/bin
./install /some/bin  # or elsewhere
```

Requires `tmux` and `claude` on PATH. Also adds zsh completion to `~/.zshrc`.

`cc` is the C compiler's name too. Calls that look like a compile (a leading
flag other than `-d`/`-p`/`-h`, or a source/object file argument) are passed
to `/usr/bin/cc`, so builds keep working.

## Usage

```
cc                              list sessions
cc NAME [DIR] [-- FLAGS]        attach to NAME, or create it and start claude
cc -p PROJECT NAME [-- FLAGS]   same, using PROJECT's dir and flags
cc -d ...                       same, without attaching
cc new [-d] [-p PROJECT] NAME [DIR] [-- FLAGS]   create; fail if NAME exists
cc attach NAME                  attach; fail if NAME is missing
cc restart [-d] NAME            kill and recreate with the same dir and flags
cc kill NAME...                 kill sessions
cc kill --all [-y]              kill every session
cc projects                     show configured projects
```

`DIR` defaults to the dir of `PROJECT`, or of a project called `NAME`, else the
current directory. `FLAGS` go to claude, after the project's own flags.

```sh
cc myapp                        # project dir from config
cc -p myapp 042-fix-login       # task session in the myapp dir
cc spike ~/Projects/foo -- --model opus
cc restart spike                # same dir, same flags
```

## Projects

`~/.config/cc/projects`, one per line:

```
NAME DIR [CLAUDE FLAGS...]
```

## ls

```
NAME   STATE   ATTACHED  UPTIME  DIR
myapp  claude  yes       2h14m   ~/Projects/myapp
spike  shell   no        3d1h    ~/Projects/foo
```

`STATE` is `claude` while claude runs, `shell` once it has exited, and `?` for
tmux sessions cc did not create. cc lists and manages every session on the
default tmux server, so `kill --all` includes those too.

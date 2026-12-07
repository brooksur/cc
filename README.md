# ccs

Manage Claude Code sessions in tmux. Each session is a tmux session running
`claude --remote-control NAME`, dropping to a shell when claude exits.

## Install

```sh
./install            # symlinks cc into ~/.local/bin
./install /some/bin  # or elsewhere
```

Requires `tmux` and `claude` on PATH.

## Usage

```
cc                              list sessions
cc NAME [DIR] [-- FLAGS]        attach to NAME, or create it and start claude
cc -d NAME [DIR] [-- FLAGS]     same, without attaching
cc new [-d] NAME [DIR] [-- FLAGS]   create; fail if NAME exists
cc attach NAME                  attach; fail if NAME is missing
cc restart [-d] NAME            kill and recreate with the same dir and flags
cc kill NAME...                 kill sessions
cc kill --all [-y]              kill every session
cc projects                     show configured projects
```

`DIR` defaults to the project dir for `NAME`, else the current directory.
`FLAGS` go to claude, after any flags configured for the project.

```sh
cc myapp                        # project dir from config
cc spike ~/Projects/foo -- --model opus
cc restart spike                # same dir, same flags
```

## Projects

`~/.config/ccs/projects`, one per line:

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

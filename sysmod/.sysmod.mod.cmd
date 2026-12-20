savedcmd_sysmod.mod := printf '%s\n'   sysmod.o | awk '!x[$$0]++ { print("./"$$0) }' > sysmod.mod

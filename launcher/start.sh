# Tankz. The MPC runs start32.sh or start64.sh, which run this.
# 1. Look around while the MPC software still runs. If anything is missing, stop here: nothing is lost.
# 2. Close the MPC software (Akai's documented way) and run the game.
# 3. Start the MPC software again, whatever happened. log.txt beside this file tells about the last start.

here=${AZ0X_SCRIPT_SRCDIR:-$(pwd)}
log=$here/log.txt
temp=/run/tankz-app

if ! mkdir "$temp" 2>/dev/null; then                      # pressed twice, or left behind
    kill -0 "$(cat "$temp/pid" 2>/dev/null)" 2>/dev/null && exit 0
    rm -rf "$temp"
    mkdir "$temp" || exit 1
fi
echo $$ > "$temp/pid"
: > "$log" 2>/dev/null || log=/dev/null
say() { echo "$(date '+%Y-%m-%d %H:%M:%S') $*" >> "$log"; }

stopped=
finish() {
    trap - EXIT INT TERM HUP
    if [ -n "$stopped" ]; then
        sync
        systemctl start acvs >> "$log" 2>&1
        say "MPC software started again"
        sleep ${settle:-10}
        if systemctl is-failed --quiet acvs; then         # known on a Live III: the start picture kept the screen
            say "it failed, trying once more"
            az0x-splashctl drop-display >> "$log" 2>&1
            systemctl reset-failed acvs >> "$log" 2>&1
            systemctl start acvs >> "$log" 2>&1
        fi
        sync
    fi
    rm -rf "$temp"
}
trap finish EXIT
trap 'exit 1' INT TERM HUP

app=$temp/tankz                                          # the drive may not allow programs to run from it, so it runs from memory
cp "$here/bin/tankz-$kind" "$app" && chmod 755 "$app" || { say "the program could not be copied"; exit 1; }
"$app" --check "$here" >> "$log" 2>&1 || { say "not started; the MPC was left alone"; exit 1; }

sync
stopped=yes
systemctl stop acvs >> "$log" 2>&1 || { say "the MPC software would not stop"; exit 1; }
"$app" "$here" >> "$log" 2>&1
say "Tankz ended ($?)"

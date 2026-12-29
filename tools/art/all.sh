# every 3D picture, one after the other (one graphics card). bash tools/art/all.sh
B="${BLENDER:-/c/Program Files/Blender Foundation/Blender 5.1/blender.exe}"; cd "$(dirname "$0")/../.."; mkdir -p build/log
for n in ui ranges island units things faces heroes; do "$B" -b -P tools/art/render.py -- $n > build/log/$n.txt 2>&1; echo "$n done"; grep -E "Traceback|Error:|line [0-9]+, in" build/log/$n.txt | grep -v HIP; done; exit 0

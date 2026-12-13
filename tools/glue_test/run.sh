#!/bin/bash
# start the fake game, set up a dig/load/dump job over HTTP as the page does, let it run
cd "$(dirname "$0")"; mkdir -p mods/fleet_board; rm -f mods/fleet_board/plan.json
FB_PORT=8790 timeout 300 ../../build/fake_game ${1:-400} ${2:-4} > hostl.log 2>&1 &
until curl -s localhost:8790/api/state >/dev/null; do sleep 0.3; done
H='-H X-Fleet-Board:1 -H Content-Type:application/json'; U=localhost:8790/api/cmd
J=$(curl -s $H -d '{"op":"dig.here","loader":"large_loader_2","x":0,"z":0,"h":0}' $U)
D=$(curl -s $H -d '{"op":"place.set","kind":"dump","x":-60,"z":-60,"h":-135}' $U)
DID=$(echo $D | python3 -c "import json,sys;print(json.load(sys.stdin)['id'])"); JID=$(echo $J | python3 -c "import json,sys;print(json.load(sys.stdin)['job'])")
curl -s $H -d "{\"op\":\"job.set\",\"id\":$JID,\"dump\":$DID,\"trucks\":[\"hauler_2\",\"hauler_3\"]}" $U >/dev/null
curl -s $H -d "{\"op\":\"job.start\",\"id\":$JID}" $U; echo
wait

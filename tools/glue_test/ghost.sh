#!/bin/bash
# a guest gets into a machine and leaves their figure standing in front of a truck (FB_GHOST in fake_game.cpp): the truck
# must not wait for it, and the figure must count again once the guest is out. Prints what the board says every 2 s
cd "$(dirname "$0")"; mkdir -p mods/fleet_board; rm -f mods/fleet_board/plan.json
FB_GHOST=1 FB_PORT=8791 timeout 120 ${GAME:-../../build/fake_game} ${1:-90} ${2:-4} > ghost.log 2>&1 & GAME_PID=$!
until curl -s localhost:8791/api/state >/dev/null; do sleep 0.3; done
H='-H X-Fleet-Board:1 -H Content-Type:application/json'; U=localhost:8791/api/cmd
curl -s $H -d '{"op":"machine.goto","name":"hauler_2","x":-10,"z":-30,"h":-90}' $U; echo
while kill -0 $GAME_PID 2>/dev/null; do
  curl -s localhost:8791/api/state | python3 -c "
import json,sys
s=json.load(sys.stdin); m={x['name']:x for x in s['machines']}; w=m.get('walker_2'); h=m['hauler_2']
print('t=%5.1f walker_2 %-22s hauler_2 at (%.1f, %.1f): %s' % (s['t'], 'at (%.1f, %.1f)' % (w['x'], w['z']) if w else 'not on the board', h['x'], h['z'], h.get('run', {}).get('why', '')))" 2>/dev/null
  sleep 2
done
wait $GAME_PID
grep -E "guest|walker" ghost.log

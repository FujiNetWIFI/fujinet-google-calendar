; Boot Google Calendar from host slot 2 (tools/osi-shot.sh's TNFS_RTT runs:
; the rig's tnfsd on 127.0.0.1): CONFIG mounts it in drive A read-only, and
; ESC boots it through the card's floppy.
wait "HOST SLOTS" 60
sleep 1
type D
sleep 1
type \r
wait "GCAL.65D" 60
sleep 1
type \r
wait "RET R/O W R/W" 20
sleep 1
type \r
wait "ESC BACK TO THE HOSTS" 30
sleep 1
key ESC 0.3
wait "HOST SLOTS" 20
sleep 1
key ESC 0.3

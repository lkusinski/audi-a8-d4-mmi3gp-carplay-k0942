# RX22 experimental K0742 receiver
Derived from RX21a. See delta/R11-README.txt for installation limits.
This is a source snapshot. No QNX SDK or private device data included.
The media worker uses spawn and anonymous-after-open shared memory.
High profile level 3.0/3.1 progressive AVC at 720x432 and 800x480 may use
the OEM player. Slot size 65536 bytes, replay bound 768 KiB or 90 frames.
A stall over 2500 ms, worker error or backpressure returns to libavc.
Loss of foreground stops the video path. An advancing clock cannot prove
visible output, decode hardware use, lower latency or lower CPU load.
Host tests used simulated QNX services. See tests for development harnesses
requiring local path adjustments and an external FFmpeg build.

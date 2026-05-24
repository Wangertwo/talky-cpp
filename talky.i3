# vim: ft=i3config
# Hold F1 to talk, release to transcribe + inject.

bindsym           F1 exec --no-startup-id /home/kirsley/Codes/github.com/Wangertwo/talky-c++/build/talky start
bindsym --release F1 exec --no-startup-id /home/kirsley/Codes/github.com/Wangertwo/talky-c++/build/talky stop

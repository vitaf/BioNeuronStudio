#!/bin/bash
echo "WRAPPER: pid=$$ ppid=$PPID cmd=$* ulimits=$(ulimit -s) $(ulimit -v)" >> /tmp/wrapper.log
ulimit -s 1048576
ulimit -v unlimited
ulimit -d unlimited
ulimit -m unlimited
exec "$@"

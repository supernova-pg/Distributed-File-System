#!/bin/bash

echo "Starting Name Server..."
./bin/name_server > ns_out.log 2>&1 &
NS_PID=$!
sleep 1

echo "Starting Storage Server..."
./bin/storage_server 127.0.0.1 8081 > ss_out.log 2>&1 &
SS_PID=$!
sleep 1

echo "Running Client Tests..."
cat << 'EOF' | ./bin/client_app 127.0.0.1 > client_out.log 2>&1
test_user
CREATE test1.txt
CREATE test2.txt
VIEW
INFO test1.txt
WRITE test1.txt 1
1 hello
2 world
DONE
READ test1.txt
CHECKPOINT test1.txt v1
WRITE test1.txt 1
3 testing
DONE
READ test1.txt
REVERT test1.txt v1
READ test1.txt
LIST
EXIT
EOF

echo "Stopping servers..."
kill -9 $NS_PID $SS_PID
sleep 1

echo "=== Client Output ==="
cat client_out.log
echo "====================="

echo "=== NS Output ==="
cat ns_out.log
echo "====================="

echo "=== SS Output ==="
cat ss_out.log
echo "====================="

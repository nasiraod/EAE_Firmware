#!/bin/bash
echo "*********************************************** Step 1: Cleaning build env *********************************************"
rm -rf build
cmake -B build --fresh
cmake --build build --target clean
echo "*********************************************** Step 2: Building *******************************************************"
cmake -B build
cmake --build build
echo "*********************************************** Step 3: Run PID GTest ***************************************************"
./build/test_pid
echo "*********************************************** Step 4: Starting PID controller *****************************************"
./build/main "SP, 25" &
echo "*********************************************** Step 5: Running some tests **********************************************"
./build/tcp_client "SP, 50"
./build/tcp_client "MEAS, 80"
sleep 10
./build/tcp_client "SP, 20"
./build/tcp_client "MEAS, 10"
sleep 10
./build/tcp_client "SP, 20"
./build/tcp_client "MEAS, 19"
sleep 10
echo "*********************************************** Step 6: Running exit test ***********************************************"
./build/tcp_client "EXIT"
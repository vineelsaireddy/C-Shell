<!-- Create a Test File: -->

dd if=/dev/urandom of=testfile.dat bs=1M count=5

<!-- "I'll create a 5MB test file with random data." -->

<!-- Demo 1: Perfect Transfer (No Loss) -->

Server Terminal: ./server 8000

Client Terminal: ./client 127.0.0.1 8000 testfile.dat received_file.dat

<!-- (Wait for it to finish. The server will print an MD5 hash.) -->

Server Terminal: (Copy the MD5 hash)

Client Terminal: md5sum testfile.dat (or openssl md5 testfile.dat)

<!-- "As you can see, the MD5 hash printed by the server matches the original file. The transfer was successful with 0% packet loss." -->

<!-- Demo 2: Reliable Transfer (With Loss) -->

Server Terminal: RUDP_LOG=1 ./server 8000 0.05

<!-- "Now, I'm restarting the server, this time with a 5% simulated packet loss (0.05) and with RUDP_LOG=1 to enable logging." -->

Client Terminal: RUDP_LOG=1 ./client 127.0.0.1 8000 testfile.dat received_file_lossy.dat

<!-- "I'm also enabling logging on the client. The transfer will be visibly slower because the client has to wait for timeouts and retransmit." -->

<!-- (Wait for it to finish. The server will print an MD5 hash.) -->

<!-- "Even with 5% packet loss, my protocol recovered. The server prints the exact same MD5 hash, proving the file is identical." -->

<!-- Demo 3: Show The Proof (Logs) -->

Server Terminal: grep -E "DROP|SND ACK" server_log.txt | tail -n 10

<!-- "If we look at the server_log.txt, we can see the DROP DATA messages where it simulated loss. We can also see the cumulative SND ACK messages." -->

Client Terminal: grep -E "TIMEOUT|RETX" client_log.txt | tail -n 10

<!-- "And in client_log.txt, we see the proof of reliability: TIMEOUT messages followed by RETX (retransmission) for the packets that were dropped. This confirms my sliding window and retransmission logic works." -->

<!-- Demo 4: Chat Mode -->

Server Terminal: ./server 8000 --chat

Client Terminal: 

<!-- (Type back and forth between the two terminals to show bi-directional chat.) -->

<!-- "Here is the chat mode, which uses select() on both sides to handle concurrent I/O." -->

Client Terminal: (Type /quit and press Enter)

<!-- "Now, the client will initiate the 4-way FIN handshake. You can see both processes have terminated gracefully." -->
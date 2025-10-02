## 📂 Project Structure
- `client.c` : main loop of the client, manages input/output and socket communication.
- `client_commands.c` : parses client commands (`/nick`, `/who`, `/whois`,`/msg`, `/msgall`, `/quit`, etc.).
- `server.c` : main server loop, manages connections with `poll()`.
- `server_commands.c` : handles server-side commands (login, nicknames, messaging, banning, etc.).
- `file_exchange_commands.c` : encapsulates all **file transfer logic**, both server-assisted and peer-to-peer (P2P):
  - Centralized upload/download (`/sendfile`, `/listfiles`, `/getfile`).
  - Peer-to-peer direct exchange (`/send <user> <filename>`, with `FILE_REQUEST`, `FILE_ACCEPT`, `FILE_REJECT`, `FILE_SEND`, `FILE_ACK`).
  - Utility helpers (`send_user_history`, `save_to_history`, etc.) to persist chat and transfer history.
- `client_list.c` : manages lists of:
   - **client_list** → currently connected clients (with socket, IP/port, nickname, login).
   - **logged_in_clients** → all known accounts (whether banned or not), loaded from `users.db` (login + password).
   - **banned_clients** → banned accounts, loaded from `banned_users.db`(login+password)
- `common.c` : helper functions for safe `read_all`/`write_all` ,socket utilities (`handle_connect`, `handle_bind`), and message preparation (`prepare_msgstruct`).
- `msg_struct.h` : defines the `struct message` and the `enum msg_type`, and the shared constants for message passing.

## 🔄 Client/Server Exchange Algorithm
 - All messages follow the two-step protocol:  
      1. Send a fixed-size `struct message` header.  
      2. Optionally send a payload of size `pld_len`.

### 1. Authentication (/login)
   -**First login with a new username** → the server registers the username/password.
      Response: type = LOGIN_OK, nick_sender = <login>.
   -**Subsequent logins** → the server checks the password.
      If it matches → LOGIN_OK,  nick_sender = <login>. 
      If it fails → LOGIN_FAIL and the client remains blocked until authentication succeeds.
   - **Banned user** (present in `banned_users.db`) → always refused with a clear message.

   ⚠️ Until a client is authenticated, all other commands are refused (server replies with an error).
   #### History
   - On login, server sends chat history from `.resa1/history/<login>.log`.


### 2. Nickname (`/nick`)
   Once authenticated, the login is automatically used as the default nickname.
   The user may change it with /nick <new_nickname>.
   - If valid and available → server accepts and stores nickname.
   - Response: `type = NICKNAME_NEW`, `nick_sender = <new_nick>`, `infos = welcome message`, `pld_len = 0`.
   - If invalid or already taken → server rejects and asks again.
   - Response: `type = UNICAST_SEND`, `nick_sender = ""` (empty), `infos = error message`, `pld_len = 0`.
   This mechanism lets the client know whether the nickname change was accepted (check if `nick_sender` is empty or not).

⚠️ Important:  
-**Logins are persistent once created**: a login is registered with ,its password and cannot be modified afterwards (no password change). However, users are always free to create a new login by connecting with a different login/password.
- **Nicknames are dynamic** (can be changed with `/nick` and are used in chat commands).  


### 3. Available Commands
   - `/who` →server replies with the list of connected users as a payload (not inside infos, to avoid length limits).
   - `/whois <user>` → server replies with IP, port, and connection time of that user (inside infos)
   - `/quit` → client disconnects, server removes client from the list.
   - `/msgall <message>` → broadcast a message to all connected clients except the sender 
   - `/msg <pseudo> <message>` → send a private message (unicast) to the specified user.
   - Any other message → sent as `ECHO_SEND`:
   - If the client is already registered → server echoes the message back.
   - If the client is not registered yet → server refuses and replies:  
      [Server] : You must choose a nickname first with /nick <your pseudo>

### 4. File Sharing
Two complementary mechanisms:

   #### A. Centralized (via server)
      - `/sendfile <path>` → upload a file to `.resa1/files/`.  
      - `/listfiles` → list available files on server.  
      - `/getfile <filename>` → download from server.  
      - Files are transferred in 4096-byte chunks.

   #### B. Peer-to-Peer (direct client ↔ client)
      - `/send <user> <filename>` → propose a direct transfer to another connected client.  

      **Exchange sequence:**

      1. **Sender → Server**: `FILE_REQUEST`  
         - `infos = <target_nickname>`  
         - **payload = filename**  

      2. **Server → Receiver**: forwards the request  
         - `infos = filename`  
         - No payload

      3. **Receiver decision**:  
         - If rejected: sends `FILE_REJECT`  
         - `infos = <original_sender>`  
         - **payload = filename**  
         - If accepted:  
         a. Receiver opens a temporary listening socket  
         b. Extracts its listening **port** with `getsockname()`  
         c. Sends `FILE_ACCEPT` back to the server:  
            - `infos = <original_sender>`  
            - **payload = "<port>:<filename>"**  

      4. **Server → Sender**: forwards the acceptance but **adds the receiver’s IP** (server knows it from the connection).  
         - Final `infos` delivered to sender:  
         ```
         [<receiver_ip>]:<port>:<filename>
         ```  
         - The IP address is always enclosed in square brackets (`[...]`).  
         This ensures the format is unambiguous and works with both IPv4 and IPv6:  
         - Example IPv4 → `[127.0.0.1]:39783:essai.txt`  
         - Example IPv6 → `[::1]:39783:essai.txt`  
         Without brackets, it would be hard to reliably separate the IPv6 address (which itself contains `:`) from the port and filename.

      5. **Sender → Receiver (direct P2P)**:  
         - Connects to `<receiver_ip>:<port>`  
         - Sends `FILE_SEND`  
         - `infos = <filename>`  
         - **payload =chunks of data** 

      6. **Receiver → Sender**: after saving the file to `.resa1/inbox/`, replies with `FILE_ACK`  
         - `infos = <filename>`  

      This protocol ensures:  
      - ✅ Server controls the **IP address** 
      - ✅ Receiver only needs to provide its temporary **port** 
      - ✅ Large files bypass the server (load reduced)
      - ✅ Both parties get explicit confirmation (`FILE_ACK`)  

## 🛡️ Admin User and Ban
- A special user **admin** is defined in the server(`admin:BANANA`) and only this account can use: 
   -`/ban <login>` (we ban using the login not the nickname!)  which allows the admin to forcibly disconnect another user from the server  
      - If the user is connected, they receive a `BAN_USER` message and are disconnected immediately (+ added to the banned list)  
      - If offline, the ban is still enforced and if a client tries to connect later with that login , it will be rejected .

## 🛠️ Build
make

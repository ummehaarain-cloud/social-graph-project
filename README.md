# Social Graph — Frontend Setup Guide

Aapka original DSA logic (`graph.cpp`, `graph.h`, `user.h`) **bilkul waisa hi hai** — kuch change nahi kiya. Sirf ek naya file `server.cpp` add kiya hai jo isi logic ko HTTP API ke through browser tak pohanchata hai, aur `public/` folder mein web frontend hai.

## Files
```
project/
├── graph.h / graph.cpp   ← your original DSA code (unchanged)
├── user.h                ← your original struct (unchanged)
├── users.txt             ← your original data file (unchanged)
├── server.cpp             ← NEW: wraps your code in an HTTP API
├── httplib.h              ← NEW: header-only HTTP server library
├── json.hpp                ← NEW: header-only JSON library
└── public/
    ├── index.html          ← frontend page
    ├── style.css           ← frontend styling
    └── app.js               ← frontend logic (talks to server.cpp)
```

`main.cpp` (aapka purana console menu) is folder mein include nahi kiya — agar console version bhi chahiye rahe to woh alag rakh sakte hain, dono ek sath compile nahi honge (dono mein `main()` hai).

## Compile & Run

### Windows (Dev-C++ / g++ / MinGW)
Terminal (cmd ya PowerShell) mein project folder ke andar:
```
g++ -std=c++17 -pthread server.cpp graph.cpp -o server.exe -lws2_32 -lwsock32
server.exe
```
Agar Dev-C++ IDE use karna hai: naya project banayein, `server.cpp` aur `graph.cpp` add karein, aur **Project Options → Parameters → Linker** mein `-lws2_32 -lwsock32` add karein (Windows socket support ke liye).

### Linux / Mac
```
g++ -std=c++17 -pthread server.cpp graph.cpp -o server -pthread
./server
```

## Use karna
1. Terminal mein server run karein — ye output dega: `Server running at http://localhost:8080`
2. Browser mein `http://localhost:8080` kholein
3. Frontend mein aap:
   - Sab users graph mein dekh saktay hain (draggable nodes)
   - Kisi node pe click karke uske friends, mutual friends, aur recommendations dekh saktay hain
   - "+ connect" button se do users ke beech friendship bana saktay hain
   - "+" button se naya user add kar saktay hain
   - Edge ki thickness/color friendship weight (strong/medium/weak) dikhati hai

Server chalta rahna chahiye jab tak browser mein use kar rahay ho — bilkul waise jaise koi backend server hota hai.

## Kaise kaam karta hai (viva/demo ke liye)
- `server.cpp` mein har HTTP route (e.g. `/api/bfs/Alice`) aapke `SocialGraph` class ke function ko seedha call karta hai (e.g. `g.bfsTraversal("Alice")`), result ko JSON mein convert kar ke browser ko bhejta hai.
- Frontend (`app.js`) `fetch()` se ye API calls karta hai aur result ko graph/list mein render karta hai.
- Koi DSA logic frontend mein nahi hai — BFS, mutual friends, recommendations sab kuch aapke C++ code mein hi ho raha hai. Frontend sirf visualize karta hai.

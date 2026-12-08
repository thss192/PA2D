import io,re
p='server.py'
s=open(p,encoding='utf-8').read()
s=s.replace("from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer",
"import socketserver\nfrom http.server import BaseHTTPRequestHandler, HTTPServer\n\n\nclass ThreadingHTTPServer(socketserver.ThreadingMixIn, HTTPServer):\n    daemon_threads = True")
open(p,'w',encoding='utf-8').write(s)
print('patched')

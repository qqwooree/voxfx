import http.server,os,time,sys
R=sys.argv[1]
class H(http.server.BaseHTTPRequestHandler):
    protocol_version='HTTP/1.1'
    def log_message(s,*a): pass
    def do_GET(s):
        p=os.path.join(R,os.path.basename(s.path.split('?')[0]))
        if not os.path.isfile(p): s.send_error(404); return
        d=open(p,'rb').read(); s.send_response(200); s.send_header('Content-Length',str(len(d))); s.end_headers()
        slow=os.path.exists(R+'/SLOW') and p.endswith('.zip'); n=60 if slow else 1; k=len(d)//n+1
        for i in range(0,len(d),k):
            s.wfile.write(d[i:i+k]); s.wfile.flush()
            if slow: time.sleep(8/n)
class T(http.server.ThreadingHTTPServer): daemon_threads=True
T(('127.0.0.1',8765),H).serve_forever()

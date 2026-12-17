import socket, urllib.request, re, os

os.system("fuser -k 8080/tcp 2>/dev/null")

TRANSLIT = {
    'а':'a','б':'b','в':'v','г':'g','д':'d','е':'e','ё':'yo','ж':'zh','з':'z','и':'i','й':'y',
    'к':'k','л':'l','м':'m','н':'n','о':'o','п':'p','р':'r','с':'s','т':'t','у':'u','ф':'f',
    'х':'h','ц':'ts','ч':'ch','ш':'sh','щ':'sch','ъ':'','ы':'y','ь':'','э':'e','ю':'yu','я':'ya',
    'А':'A','Б':'B','В':'V','Г':'G','Д':'D','Е':'E','Ё':'Yo','Ж':'Zh','З':'Z','И':'I','Й':'Y',
    'К':'K','Л':'L','М':'M','Н':'N','О':'O','П':'P','Р':'R','С':'S','Т':'T','У':'U','Ф':'F',
    'Х':'H','Ц':'Ts','Ч':'Ch','Ш':'Sh','Щ':'Sch','Ъ':'','Ы':'Y','Ь':'','Э':'E','Ю':'Yu','Я':'Ya'
}

def fetch_site(host):
    url = host if host.startswith('http') else 'https://' + host
    try:
        req = urllib.request.Request(url, headers={'User-Agent': 'OperaMini/8.0'})
        with urllib.request.urlopen(req, timeout=2.0) as resp:
            raw = resp.read(16384).decode('utf-8', errors='ignore')
            raw = re.sub(r'<(script|style).*?>.*?</\1>', '', raw, flags=re.S|re.I)
            text = re.sub(r'<[^>]+>', ' ', raw)
            text = re.sub(r'\s+', ' ', text).strip()
            return ''.join(TRANSLIT.get(c, c) for c in text)[:400]
    except Exception as e:
        return f"Opera Turbo [{host}]: {str(e)[:80]}"

srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
srv.bind(('0.0.0.0', 8080))
srv.listen(5)
print("Single-Packet Opera Mini Proxy запущен на :8080...")

while True:
    conn, _ = srv.accept()
    try:
        data = conn.recv(1024).decode('ascii', errors='ignore')
        m = re.search(r'Host:\s*([^\r\n]+)', data, re.I)
        host = m.group(1).strip() if m else 'info.cern.ch'
        print(f"[GET] {host}")
        body = fetch_site(host)
        packet = f"HTTP/1.0 200 OK\r\nContent-Type: text/plain\r\n\r\n{body}".encode('ascii', errors='ignore')
        conn.sendall(packet)
    except Exception as e:
        print("Err:", e)
    finally:
        conn.close()

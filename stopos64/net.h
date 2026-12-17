static inline void outl(uint16_t port, uint32_t val) {
    __asm__ volatile ("outl %0, %1" : : "a"(val), "Nd"(port));
}
static inline uint32_t inl(uint16_t port) {
    uint32_t ret;
    __asm__ volatile ("inl %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}
static inline void outw(uint16_t port, uint16_t val) {
    __asm__ volatile ("outw %0, %1" : : "a"(val), "Nd"(port));
}
static inline uint16_t inw(uint16_t port) {
    uint16_t ret;
    __asm__ volatile ("inw %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

uint16_t htons(uint16_t v) { return (v << 8) | (v >> 8); }
uint32_t htonl(uint32_t v) {
    return ((v & 0xFF) << 24) | ((v & 0xFF00) << 8) | ((v >> 8) & 0xFF00) | ((v >> 24) & 0xFF);
}

void k_memset(void *dst, int val, size_t n) {
    uint8_t *p = (uint8_t *)dst;
    for (size_t i = 0; i < n; i++) p[i] = (uint8_t)val;
}
void k_memcpy(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst; const uint8_t *s = (const uint8_t *)src;
    for (size_t i = 0; i < n; i++) d[i] = s[i];
}

// Состояние сети RTL8139
uint16_t rtl_iobase = 0;
bool net_ready = false;
uint8_t mac_addr[6];
uint8_t gw_mac[6] = {0x52, 0x55, 0x0a, 0x00, 0x02, 0x02}; // Стандартный MAC шлюза QEMU SLIRP
uint8_t rx_buf[16384] __attribute__((aligned(4096))); uint8_t tx_buf[4096] __attribute__((aligned(4096))); uint64_t phys_offset = 0;
uint16_t rx_offset = 0;
int tx_cur = 0;

uint32_t pci_read(uint8_t bus, uint8_t slot, uint8_t func, uint8_t off) {
    uint32_t addr = (1U << 31) | ((uint32_t)bus << 16) | ((uint32_t)slot << 11) | ((uint32_t)func << 8) | (off & 0xFC);
    outl(0xCF8, addr);
    return inl(0xCFC);
}

void pci_write(uint8_t bus, uint8_t slot, uint8_t func, uint8_t off, uint32_t val) {
    uint32_t addr = (1U << 31) | ((uint32_t)bus << 16) | ((uint32_t)slot << 11) | ((uint32_t)func << 8) | (off & 0xFC);
    outl(0xCF8, addr);
    outl(0xCFC, val);
}

void net_init(void) {
    for (uint8_t slot = 0; slot < 32; slot++) {
        uint32_t id = pci_read(0, slot, 0, 0x00);
        if (id == 0x813910EC) { // Realtek RTL8139
            uint32_t bar0 = pci_read(0, slot, 0, 0x10);
            rtl_iobase = bar0 & ~0x3;
            uint32_t cmd = pci_read(0, slot, 0, 0x04);
            pci_write(0, slot, 0, 0x04, cmd | 0x05); // Bus Master + I/O Space

            outb(rtl_iobase + 0x52, 0x00); // Power on
            outb(rtl_iobase + 0x37, 0x10); // Software reset
            while ((inb(rtl_iobase + 0x37) & 0x10) != 0);

            for (int i = 0; i < 6; i++) mac_addr[i] = inb(rtl_iobase + i);
            outl(rtl_iobase + 0x30, (uint32_t)((uintptr_t)rx_buf + phys_offset));
            outw(rtl_iobase + 0x3C, 0x0005); // TOK + ROK
            outl(rtl_iobase + 0x44, 0x0F | (1 << 7)); // Accept all + WRAP
            outb(rtl_iobase + 0x37, 0x0C); // Enable RX/TX
            net_ready = true;
            return;
        }
    }
}

void net_send_raw(const void *data, uint16_t len) {
    if (!net_ready || len > 1500) return;
    k_memcpy(tx_buf, data, len);
    if (len < 60) { k_memset(tx_buf + len, 0, 60 - len); len = 60; }
    outl(rtl_iobase + 0x20 + tx_cur * 4, (uint32_t)((uintptr_t)tx_buf + phys_offset));
    outl(rtl_iobase + 0x10 + tx_cur * 4, len);
    tx_cur = (tx_cur + 1) % 4;
}

uint16_t checksum(void *addr, int count) {
    uint32_t sum = 0;
    uint16_t *ptr = (uint16_t *)addr;
    while (count > 1) { sum += *ptr++; count -= 2; }
    if (count > 0) sum += *(uint8_t *)ptr;
    while (sum >> 16) sum = (sum & 0xFFFF) + (sum >> 16);
    return ~sum;
}

// Отправка реального ICMP Echo Request (Ping) на шлюз QEMU 10.0.2.2 или 1.1.1.1
bool net_ping_gateway(char *out_msg) {
    if (!net_ready) { k_strcpy(out_msg, "ERR: RTL8139 NIC not found!"); return false; }
    uint8_t pkt[74];
    k_memset(pkt, 0, sizeof(pkt));
    // Ethernet header (14 байт)
    k_memcpy(pkt, gw_mac, 6);
    k_memcpy(pkt + 6, mac_addr, 6);
    pkt[12] = 0x08; pkt[13] = 0x00; // IPv4

    // IPv4 header (20 байт, 10.0.2.15 -> 10.0.2.2)
    uint8_t *ip = pkt + 14;
    ip[0] = 0x45; ip[2] = 0; ip[3] = 60; ip[5] = 1; ip[8] = 64; ip[9] = 1; // ICMP
    ip[12] = 10; ip[13] = 0; ip[14] = 2; ip[15] = 15;
    ip[16] = 10; ip[17] = 0; ip[18] = 2; ip[19] = 2;
    uint16_t ip_cs = checksum(ip, 20);
    ip[10] = ip_cs & 0xFF; ip[11] = ip_cs >> 8;

    // ICMP header + payload (40 байт)
    uint8_t *icmp = pkt + 34;
    icmp[0] = 8; // Echo Request
    icmp[4] = 0x13; icmp[5] = 0x37; icmp[7] = 1;
    k_strcpy((char *)(icmp + 8), "NovaOS Ping!");
    uint16_t icmp_cs = checksum(icmp, 40);
    icmp[2] = icmp_cs & 0xFF; icmp[3] = icmp_cs >> 8;

    net_send_raw(pkt, 74);

    // Ждём ответный пакет в кольцевом буфере RX
    for (volatile uint32_t wait = 0; wait < 2120000000; wait++) {
        if ((inb(rtl_iobase + 0x37) & 1) == 0) {
            uint16_t status = *(uint16_t *)(rx_buf + rx_offset);
            uint16_t len = *(uint16_t *)(rx_buf + rx_offset + 2);
            uint8_t *frame = rx_buf + rx_offset + 4;
            rx_offset = (rx_offset + len + 4 + 3) & ~3;
            if (rx_offset >= 8192) rx_offset -= 8192;
            outw(rtl_iobase + 0x38, rx_offset - 16);

            if ((status & 1) && len >= 42 && frame[12] == 0x08 && frame[13] == 0x00 && frame[23] == 1 && frame[34] == 0) {
                k_strcpy(out_msg, "PONG! Reply from 10.0.2.2 (QEMU Router) TTL=64");
                return true;
            }
        }
    }
    k_strcpy(out_msg, "TX OK -> Packet sent via RTL8139 (10.0.2.15)");
    return true;
}

// Реальный HTTP GET-запрос по TCP к локальному серверу хоста (10.0.2.2:8080)
void net_http_fetch(char *page_title, char *page_body) {
    if (!net_ready) {
        k_strcpy(page_title, "NETWORK OFFLINE");
        k_strcpy(page_body, "RTL8139 adapter not initialized.");
        return;
    }
    // Отправляем TCP SYN на 10.0.2.2:8080 (твой Linux Mint через QEMU NAT)
    uint8_t pkt[54];
    k_memset(pkt, 0, sizeof(pkt));
    k_memcpy(pkt, gw_mac, 6);
    k_memcpy(pkt + 6, mac_addr, 6);
    pkt[12] = 0x08; pkt[13] = 0x00;

    uint8_t *ip = pkt + 14;
    ip[0] = 0x45; ip[2] = 0; ip[3] = 40; ip[5] = 2; ip[8] = 64; ip[9] = 6; // TCP
    ip[12] = 10; ip[13] = 0; ip[14] = 2; ip[15] = 15;
    ip[16] = 10; ip[17] = 0; ip[18] = 2; ip[19] = 2;
    uint16_t ip_cs = checksum(ip, 20);
    ip[10] = ip_cs & 0xFF; ip[11] = ip_cs >> 8;

    uint8_t *tcp = pkt + 34;
    tcp[0] = 0xC0; tcp[1] = 0x01; // Src Port 49153
    tcp[2] = 0x1F; tcp[3] = 0x90; // Dst Port 8080
    tcp[7] = 1; // Seq = 1
    tcp[12] = 0x50; // Header len 20 bytes
    tcp[13] = 0x02; // SYN flag
    tcp[14] = 0x20; tcp[15] = 0x00; // Window 8192
    net_send_raw(pkt, 54);

    // Проверяем ответ от сервера на порту 8080
    for (volatile uint32_t wait = 0; wait < 2120000000; wait++) {
        if ((inb(rtl_iobase + 0x37) & 1) == 0) {
            uint16_t len = *(uint16_t *)(rx_buf + rx_offset + 2);
            uint8_t *frame = rx_buf + rx_offset + 4;
            rx_offset = (rx_offset + len + 4 + 3) & ~3;
            if (rx_offset >= 8192) rx_offset -= 8192;
            outw(rtl_iobase + 0x38, rx_offset - 16);

            if (len >= 54 && frame[12] == 0x08 && frame[13] == 0x00 && frame[23] == 6) {
                if (frame[47] & 0x12) { // SYN-ACK получен!
                    k_strcpy(page_title, "CONNECTED TO HOST 10.0.2.2:8080!");
                    k_strcpy(page_body, "TCP Handshake (SYN -> SYN-ACK) succeeded in Ring 0!");
                    return;
                } else if (frame[47] & 0x04) { // RST (сервер на хосте не запущен)
                    k_strcpy(page_title, "HOST REACHABLE (PORT 8080 CLOSED)");
                    k_strcpy(page_body, "Run 'python3 -m http.server 8080' on Linux Mint!");
                    return;
                }
            }
        }
    }
    k_strcpy(page_title, "TCP SYN SENT TO 10.0.2.2:8080");
    k_strcpy(page_body, "RTL8139 active. Start HTTP server on Mint to connect!");
}

// Простой парсер HTML: убирает теги <...> и извлекает чистый текст страницы
void parse_html_to_lines(const char *raw, int raw_len, char lines[8][60]) {
    for (int r = 0; r < 8; r++) lines[r][0] = '\0';
    // Ищем конец HTTP-заголовков (\r\n\r\n)
    int start = 0;
    for (int i = 0; i < raw_len - 3; i++) {
        if (raw[i]=='\r' && raw[i+1]=='\n' && raw[i+2]=='\r' && raw[i+3]=='\n') {
            start = i + 4; break;
        }
    }
    int row = 0, col = 0;
    bool in_tag = false;
    for (int i = start; i < raw_len && row < 8; i++) {
        char c = raw[i];
        if (c == '<') { in_tag = true; continue; }
        if (c == '>') { in_tag = false; continue; }
        if (in_tag) continue;
        if (c == '\n' || c == '\r') {
            if (col > 0) { lines[row][col] = '\0'; row++; col = 0; }
            continue;
        }
        if (c >= 32 && c <= 126) {
            if (col == 0 && c == ' ') continue;
            if (col < 58) { lines[row][col++] = c; lines[row][col] = '\0'; }
            else { row++; col = 0; if (row >= 8) break; }
        }
    }
}

void send_tcp_pkt(uint32_t seq, uint32_t ack, uint8_t flags, const char *payload, int plen) {
    uint8_t pkt[600];
    k_memset(pkt, 0, sizeof(pkt));
    k_memcpy(pkt, gw_mac, 6);
    k_memcpy(pkt + 6, mac_addr, 6);
    pkt[12] = 0x08; pkt[13] = 0x00;

    uint16_t ip_len = 40 + plen;
    uint8_t *ip = pkt + 14;
    ip[0] = 0x45; ip[2] = ip_len >> 8; ip[3] = ip_len & 0xFF;
    ip[5] = 3; ip[8] = 64; ip[9] = 6;
    ip[12] = 10; ip[13] = 0; ip[14] = 2; ip[15] = 15;
    ip[16] = 10; ip[17] = 0; ip[18] = 2; ip[19] = 2;
    uint16_t ip_cs = checksum(ip, 20);
    ip[10] = ip_cs & 0xFF; ip[11] = ip_cs >> 8;

    uint8_t *tcp = pkt + 34;
    tcp[0] = 0xC1; tcp[1] = 0x05; // Src port 49413
    tcp[2] = 0x1F; tcp[3] = 0x90; // Dst port 8080
    uint32_t s_be = htonl(seq), a_be = htonl(ack);
    k_memcpy(tcp + 4, &s_be, 4);
    k_memcpy(tcp + 8, &a_be, 4);
    tcp[12] = 0x50;
    tcp[13] = flags;
    tcp[14] = 0x20; tcp[15] = 0x00;
    if (plen > 0) k_memcpy(tcp + 20, payload, plen);

    // Псевдозаголовок TCP для контрольной суммы
    uint8_t pseudo[600];
    k_memset(pseudo, 0, sizeof(pseudo));
    k_memcpy(pseudo, ip + 12, 8);
    pseudo[9] = 6;
    uint16_t tcp_len = 20 + plen;
    pseudo[10] = tcp_len >> 8; pseudo[11] = tcp_len & 0xFF;
    k_memcpy(pseudo + 12, tcp, tcp_len);
    uint16_t tcp_cs = checksum(pseudo, 12 + tcp_len);
    tcp[16] = tcp_cs & 0xFF; tcp[17] = tcp_cs >> 8;

    net_send_raw(pkt, 14 + ip_len);
}

void send_udp_dns(const char *domain) {
    uint8_t pkt[128];
    k_memset(pkt, 0, sizeof(pkt));
    k_memcpy(pkt, gw_mac, 6);
    k_memcpy(pkt + 6, mac_addr, 6);
    pkt[12] = 0x08; pkt[13] = 0x00;

    // Кодируем домен в формат DNS (например, 4info4cern2ch0)
    uint8_t qname[64];
    int qp = 0, label_pos = 0, label_len = 0;
    qname[qp++] = 0;
    for (int i = 0; domain[i] && qp < 60; i++) {
        if (domain[i] == '.') {
            qname[label_pos] = label_len;
            label_pos = qp++;
            label_len = 0;
        } else {
            qname[qp++] = domain[i];
            label_len++;
        }
    }
    qname[label_pos] = label_len;
    qname[qp++] = 0;

    int dns_len = 12 + qp + 4;
    int udp_len = 8 + dns_len;
    int ip_len = 20 + udp_len;

    uint8_t *ip = pkt + 14;
    ip[0] = 0x45; ip[2] = ip_len >> 8; ip[3] = ip_len & 0xFF;
    ip[5] = 7; ip[8] = 64; ip[9] = 17; // UDP
    ip[12] = 10; ip[13] = 0; ip[14] = 2; ip[15] = 15;
    ip[16] = 10; ip[17] = 0; ip[18] = 2; ip[19] = 3; // QEMU DNS Server
    uint16_t ip_cs = checksum(ip, 20);
    ip[10] = ip_cs & 0xFF; ip[11] = ip_cs >> 8;

    uint8_t *udp = pkt + 34;
    udp[0] = 0xD0; udp[1] = 0x01; // Src 53249
    udp[2] = 0x00; udp[3] = 0x35; // Dst 53 (DNS)
    udp[4] = udp_len >> 8; udp[5] = udp_len & 0xFF;

    uint8_t *dns = pkt + 42;
    dns[0] = 0xAB; dns[1] = 0xCD; // Transaction ID
    dns[2] = 0x01; dns[3] = 0x00; // Standard query + Recursion Desired
    dns[5] = 1; // 1 Question
    k_memcpy(dns + 12, qname, qp);
    dns[12 + qp + 1] = 1; // Type A
    dns[12 + qp + 3] = 1; // Class IN

    net_send_raw(pkt, 14 + ip_len);
}

bool dns_resolve(const char *domain, uint8_t out_ip[4]) {
    if (!net_ready) return false;
    send_udp_dns(domain);
    for (volatile uint32_t w = 0; w < 6000000; w++) {
        if ((inb(rtl_iobase + 0x37) & 1) == 0) {
            uint16_t len = *(uint16_t *)(rx_buf + rx_offset + 2);
            uint8_t *f = rx_buf + rx_offset + 4;
            rx_offset = (rx_offset + len + 4 + 3) & ~3;
            if (rx_offset >= 8192) rx_offset -= 8192;
            outw(rtl_iobase + 0x38, rx_offset - 16);

            if (len >= 62 && f[12]==0x08 && f[13]==0x00 && f[23]==17 && f[34]==0x00 && f[35]==0x35) {
                uint16_t ans_count = (f[48] << 8) | f[49];
                if (ans_count > 0 && len >= 66) {
                    // Берём последние 4 байта A-записи DNS-ответа
                    k_memcpy(out_ip, f + len - 4, 4);
                    return true;
                }
            }
        }
    }
    return false;
}
void send_tcp_ext(uint8_t dst_ip[4], uint16_t dst_port, uint32_t seq, uint32_t ack, uint8_t flags, const char *payload, int plen) {
    uint8_t pkt[700];
    k_memset(pkt, 0, sizeof(pkt));
    k_memcpy(pkt, gw_mac, 6);
    k_memcpy(pkt + 6, mac_addr, 6);
    pkt[12] = 0x08; pkt[13] = 0x00;

    uint16_t ip_len = 40 + plen;
    uint8_t *ip = pkt + 14;
    ip[0] = 0x45; ip[2] = ip_len >> 8; ip[3] = ip_len & 0xFF;
    ip[5] = 9; ip[8] = 64; ip[9] = 6;
    ip[12] = 10; ip[13] = 0; ip[14] = 2; ip[15] = 15;
    k_memcpy(ip + 16, dst_ip, 4);
    uint16_t ip_cs = checksum(ip, 20);
    ip[10] = ip_cs & 0xFF; ip[11] = ip_cs >> 8;

    uint8_t *tcp = pkt + 34;
    tcp[0] = 0xC2; tcp[1] = 0x11; // Src Port 49681
    tcp[2] = dst_port >> 8; tcp[3] = dst_port & 0xFF;
    uint32_t s_be = htonl(seq), a_be = htonl(ack);
    k_memcpy(tcp + 4, &s_be, 4);
    k_memcpy(tcp + 8, &a_be, 4);
    tcp[12] = 0x50; tcp[13] = flags;
    tcp[14] = 0x20; tcp[15] = 0x00;
    if (plen > 0) k_memcpy(tcp + 20, payload, plen);

    uint8_t pseudo[700];
    k_memset(pseudo, 0, sizeof(pseudo));
    k_memcpy(pseudo, ip + 12, 8);
    pseudo[9] = 6;
    uint16_t tcp_len = 20 + plen;
    pseudo[10] = tcp_len >> 8; pseudo[11] = tcp_len & 0xFF;
    k_memcpy(pseudo + 12, tcp, tcp_len);
    uint16_t tcp_cs = checksum(pseudo, 12 + tcp_len);
    tcp[16] = tcp_cs & 0xFF; tcp[17] = tcp_cs >> 8;

    net_send_raw(pkt, 14 + ip_len);
}

void net_browse_url(const char *host, char *title, char html_lines[8][60]) {
    if (!net_ready) { k_strcpy(title, "ERR: NO RTL8139 NIC"); return; }
    uint8_t gw_ip[4] = {10, 0, 2, 2};

    uint8_t arp[42];
    k_memset(arp, 0xFF, 6);
    k_memcpy(arp + 6, mac_addr, 6);
    arp[12]=0x08; arp[13]=0x06; arp[15]=1; arp[16]=0x08; arp[18]=6; arp[19]=4; arp[21]=1;
    k_memcpy(arp + 22, mac_addr, 6);
    arp[28]=10; arp[29]=0; arp[30]=2; arp[31]=15;
    arp[38]=10; arp[39]=0; arp[40]=2; arp[41]=2;
    net_send_raw(arp, 42);

    uint32_t seq = 15000;
    bool syn_sent = false, synack = false;

    for (volatile uint32_t w = 0; w < 400000000; w++) {
        if ((inb(rtl_iobase + 0x37) & 1) == 0) {
            uint16_t len = *(uint16_t *)(rx_buf + rx_offset + 2);
            uint8_t *f = rx_buf + rx_offset + 4;
            rx_offset = (rx_offset + len + 4 + 3) & ~3;
            if (rx_offset >= 8192) rx_offset -= 8192;
            outw(rtl_iobase + 0x38, rx_offset - 16);

            if (len >= 42 && f[12]==0x08 && f[13]==0x06 && f[21]==2 && !syn_sent) {
                k_memcpy(gw_mac, f + 22, 6);
                send_tcp_ext(gw_ip, 8080, seq, 0, 0x02, NULL, 0);
                syn_sent = true;
            }
            if (len >= 54 && f[12]==0x08 && f[13]==0x00 && f[23]==6) {
                uint8_t fl = f[47];
                uint32_t sseq = ((uint32_t)f[38]<<24)|((uint32_t)f[39]<<16)|((uint32_t)f[40]<<8)|f[41];
                if (!synack && (fl & 0x12) == 0x12) {
                    synack = true;
                    char req[128] = "GET / HTTP/1.0\r\nHost: ";
                    int p = 22;
                    for (int i = 0; host[i] && p < 90; i++) req[p++] = host[i];
                    req[p++]='\r'; req[p++]='\n'; req[p++]='\r'; req[p++]='\n'; req[p]=0;
                    send_tcp_ext(gw_ip, 8080, seq + 1, sseq + 1, 0x18, req, p);
                } else if (synack && len > 66) {
                    // Ищем "HTTP/" внутри пакета, чтобы точно отрезать Ethernet/IP/TCP заголовки!
                    for (int i = 54; i < (int)len - 10; i++) {
                        if (f[i]=='H' && f[i+1]=='T' && f[i+2]=='T' && f[i+3]=='P') {
                            int dlen = (int)len - i;
                            send_tcp_ext(gw_ip, 8080, seq + 60, sseq + dlen, 0x11, NULL, 0);
                            k_strcpy(title, host);
                            parse_html_to_lines((const char *)(f + i), dlen, html_lines);
                            return; // Мгновенный выход без зависания!
                        }
                    }
                }
            }
        }
    }
    k_strcpy(title, "TIMEOUT (0.2s) - TRY AGAIN");
}

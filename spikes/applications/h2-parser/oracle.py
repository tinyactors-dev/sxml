"""Generate deterministic, offline test inputs with hyper-h2, hyperframe and python-hpack."""
import json
from h2.config import H2Configuration
from h2.connection import H2Connection
from hpack import Encoder
from hyperframe.frame import (SettingsFrame, HeadersFrame, ContinuationFrame, DataFrame,
    PriorityFrame, RstStreamFrame, PushPromiseFrame, PingFrame, GoAwayFrame, WindowUpdateFrame)

def hx(b): return b.hex()
def pairs(values): return [[hx(k), hx(v)] for k, v in values]

client = H2Connection(H2Configuration(client_side=True))
server = H2Connection(H2Configuration(client_side=False))
client.initiate_connection()
server.initiate_connection()
req = [(b":method", b"GET"), (b":scheme", b"https"), (b":authority", b"example.org"),
       (b":path", b"/hello"), (b"x-repeat", b"repeated header value")]
client.send_headers(1, req, end_stream=True)
client.send_headers(3, req, end_stream=True)
wire = client.data_to_send()
server.receive_data(wire)
resp = [(b":status", b"200"), (b"content-type", b"text/plain")]
server.send_headers(1, resp)
server.send_data(1, b"hello", end_stream=True)
reply = server.data_to_send()
client.receive_data(reply)

enc = Encoder()
all_bytes = bytes(range(256))
headers = [(b":status", b"200"), (b"x-binary", all_bytes)]
block = enc.encode(headers)
split = 11
frames = [
    SettingsFrame(settings={1:2048, 0xee:38797}),
    HeadersFrame(1, data=block[:split], flags=['PADDED','PRIORITY','END_STREAM'], pad_length=2,
                 depends_on=0, exclusive=True, stream_weight=255),
    ContinuationFrame(1, data=block[split:], flags=['END_HEADERS']),
    PriorityFrame(3, depends_on=1, stream_weight=31),
    PingFrame(opaque_data=b'12345678', flags=['ACK']),
    WindowUpdateFrame(0, window_increment=2147483647),
    DataFrame(3, data=b'abcdef', flags=['PADDED','END_STREAM'], pad_length=3),
    RstStreamFrame(3, error_code=8),
    PushPromiseFrame(1, promised_stream_id=2, data=enc.encode(req), flags=['END_HEADERS']),
    GoAwayFrame(last_stream_id=3, error_code=0, additional_data=b'bye'),
]
# Independently vary indexing, table capacity, string coding and privacy flags across blocks.
codec = Encoder()
stories = []
from hpack import NeverIndexedHeaderTuple
for i in range(32):
    if i % 8 == 0:
        codec.header_table_size = [0, 128, 512, 2048][i // 8]
    values = [(b":path", b"/page/" + str(i % 3).encode()),
              (b"x-shared", b"fixed"), NeverIndexedHeaderTuple(b"x-private", bytes([i]))]
    data = codec.encode(values, huffman=bool(i % 2))
    stories.append(dict(block=hx(data), fields=pairs(values)))
print(json.dumps(dict(client=hx(wire), server=hx(reply), request=pairs(req), response=pairs(resp),
                      frames=hx(b''.join(f.serialize() for f in frames)), fields=pairs(headers), stories=stories)))

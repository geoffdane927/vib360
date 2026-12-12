import os
import struct


class BinaryFileReader:
  def __init__(self, filepath):
    self.f = open(filepath, 'rb')
    self.filesize = os.path.getsize(filepath)
    self.base_offset = 0

  def seek(self, offs):
    self.f.seek(offs + self.base_offset)
    return self

  def tell(self):
    return self.f.tell()

  def set_base_offset(self, offs):
    self.base_offset = offs
    return self

  def read(self, size):
    return self.f.read(size)

  def read_int8(self):
    return struct.unpack('b', self.f.read(1))[0]

  def read_nint8(self, n):
    return struct.unpack('b' * n, self.f.read(n))

  def read_uint8(self):
    return self.f.read(1)[0]

  def read_nuint8(self, n):
    return list(self.f.read(n))

  def read_int16(self):
    return struct.unpack('<h', self.f.read(2))[0]

  def read_nint16(self, n):
    return struct.unpack('<' + 'h' * n, self.f.read(n * 2))

  def read_uint16(self):
    return struct.unpack('<H', self.f.read(2))[0]

  def read_nuint16(self, n):
    return struct.unpack('<' + 'H' * n, self.f.read(n * 2))

  def read_int32(self):
    return struct.unpack('<i', self.f.read(4))[0]

  def read_uint32(self):
    return struct.unpack('<I', self.f.read(4))[0]

  def read_string(self, max_len):
    buf = self.f.read(max_len)
    return buf.split(b'\0', 1)[0].decode('ascii')

  def skip(self, length):
    self.f.read(length)
    return self

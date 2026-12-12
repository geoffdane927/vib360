# NOTE: This is a Vib-Ribbon-specific TMD importer, not a general PS1 importer.
# Supports the small set of primitive modes used by Vib-Ribbon.

if "bpy" in locals():
  import importlib
  if "readutil" in locals():
    importlib.reload(readutil)

import bpy
import os
from .readutil import readutil


class TmdImportError(Exception):
  pass


class ObjectEntry:
  def __init__(self, f):
    self.vert_top = f.read_uint32()
    self.n_vert = f.read_uint32()
    self.normal_top = f.read_uint32()
    self.n_normal = f.read_uint32()
    self.primitive_top = f.read_uint32()
    self.n_primitive = f.read_uint32()
    self.scale = f.read_uint32()


class TmdParser:
  def __init__(self):
    self.basename = ''

  def parse(self, filepath):
    self.basename = os.path.splitext(os.path.basename(filepath))[0]
    f = readutil.BinaryFileReader(filepath)
    f.seek(0x8)
    object_count = f.read_uint32()
    objects = [ObjectEntry(f) for _ in range(object_count)]

    for i, entry in enumerate(objects):
      f.seek(entry.vert_top + 0xC)
      vertices = [[v / 0x800 for v in f.read_nint16(4)][:3]
                  for _ in range(entry.n_vert)]
      faces = []
      f.seek(entry.primitive_top + 0xC)
      for _ in range(entry.n_primitive):
        olen, ilen, flag, mode = f.read_nuint8(4)
        if mode == 0x40:
          f.read_nuint8(4)
          pair = f.read_nuint16(2)
          if pair[0] != pair[1]:
            faces.append(pair)
        elif mode == 0x21:
          f.read_nuint8(4)
          faces.append(f.read_nuint16(3))
          f.skip(2)
        elif mode == 0x29:
          f.read_nuint8(4)
          faces.append(list(set(f.read_nuint16(4))))
        else:
          raise TmdImportError(
            f'Unrecognized primitive mode {hex(mode)} at offset {hex(f.tell() - 1)}')

      name = f'{self.basename}_m_{i}_{entry.primitive_top:#010x}'
      mesh = bpy.data.meshes.new(name + '_mesh_data')
      mesh.from_pydata(vertices, [], faces)
      mesh.update()
      obj = bpy.data.objects.new(name, mesh)
      bpy.context.scene.collection.objects.link(obj)
      obj.select_set(state=True)


def load(context, filepath):
  try:
    TmdParser().parse(filepath)
  except (TmdImportError, OSError, ValueError, IndexError) as err:
    return 'CANCELLED', str(err)
  return 'FINISHED', ''

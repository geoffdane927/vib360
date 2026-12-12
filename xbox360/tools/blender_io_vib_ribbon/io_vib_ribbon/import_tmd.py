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
    if object_count > 4096:
      raise TmdImportError(f'Implausible TMD object count: {object_count}')
    objects = [ObjectEntry(f) for _ in range(object_count)]

    for i, entry in enumerate(objects):
      if entry.n_vert > 65535 or entry.n_primitive > 65535:
        raise TmdImportError(f'Implausible geometry count in object {i}')
      f.seek(entry.vert_top + 0xC)
      vertices = [[v / 0x800 for v in f.read_nint16(4)][:3]
                  for _ in range(entry.n_vert)]
      edges = []
      faces = []
      f.seek(entry.primitive_top + 0xC)
      for _ in range(entry.n_primitive):
        olen, ilen, flag, mode = f.read_nuint8(4)
        if mode == 0x40:
          f.read_nuint8(4)
          pair = f.read_nuint16(2)
          if pair[0] != pair[1]:
            edges.append(tuple(pair))
        elif mode == 0x21:
          f.read_nuint8(4)
          faces.append(tuple(f.read_nuint16(3)))
          f.skip(2)
        elif mode == 0x29:
          f.read_nuint8(4)
          quad = list(dict.fromkeys(f.read_nuint16(4)))
          if len(quad) >= 3:
            faces.append(tuple(quad))
        else:
          raise TmdImportError(
            f'Unrecognized primitive mode {hex(mode)} at offset {hex(f.tell() - 1)}')

      for primitive in edges + [index for face in faces for index in face]:
        if any(index >= len(vertices) for index in primitive) if isinstance(primitive, tuple) else primitive >= len(vertices):
          raise TmdImportError(f'Primitive references a vertex outside object {i}')

      name = f'{self.basename}_m_{i}_{entry.primitive_top:#010x}'
      mesh = bpy.data.meshes.new(name + '_mesh_data')
      mesh.from_pydata(vertices, edges, faces)
      mesh.update()
      obj = bpy.data.objects.new(name, mesh)
      bpy.context.scene.collection.objects.link(obj)
      obj.select_set(state=True)


def load(context, filepath):
  try:
    TmdParser().parse(filepath)
  except (TmdImportError, OSError, ValueError, IndexError, EOFError) as err:
    return 'CANCELLED', str(err)
  return 'FINISHED', ''

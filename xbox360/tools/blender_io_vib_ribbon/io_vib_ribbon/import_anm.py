import bpy
import math
import os
from .readutil import readutil


class AnmImportError(Exception):
  pass


class AnmParser:
  def parse(self, filepath):
    objects = bpy.context.selected_objects
    if not objects:
      raise AnmImportError('Select every object from the model before importing ANM.')
    self.basename = os.path.splitext(os.path.basename(filepath))[0]
    f = readutil.BinaryFileReader(filepath)
    f.seek(0x4)
    frame_count = f.read_uint16()
    offsets = [v * 2 for v in f.read_nuint16(frame_count + 1)]
    frame_base = bpy.context.scene.frame_current
    all_curves = [None for _ in objects]

    def get_curve(action, path, index):
      curve = action.fcurves.find(path, index=index)
      return curve if curve else action.fcurves.new(path, index=index)

    def get_object_curves(index):
      obj = objects[index]
      if not obj.animation_data:
        obj.animation_data_create()
      if not obj.animation_data.action:
        obj.animation_data.action = bpy.data.actions.new(f'{obj.name}_ANM')
      action = obj.animation_data.action
      if all_curves[index] is None:
        all_curves[index] = [
          get_curve(action, 'rotation_euler', i) for i in range(3)] + [
          get_curve(action, 'scale', i) for i in range(3)] + [
          get_curve(action, 'location', i) for i in range(3)]
      return obj, all_curves[index]

    for frame in range(frame_count):
      f.seek(offsets[frame])
      active = set()
      while f.tell() < offsets[frame + 1]:
        obj_index, flags = f.read_nuint8(2)
        if obj_index >= len(objects):
          raise AnmImportError(
            f'ANM object index {obj_index} exceeds selected object count {len(objects)}')
        rot = [v / 0x1000 * math.pi * 2 for v in f.read_nint16(3)] if flags & 1 else None
        scale = [v / 0x1000 for v in f.read_nint16(3)] if flags & 2 else None
        pos = [v / 0x800 for v in f.read_nint16(3)] if flags & 4 else None
        active.add(obj_index)
        obj, curves = get_object_curves(obj_index)
        if rot:
          obj.rotation_mode = 'XYZ'
          for i, value in enumerate(rot):
            point = curves[i].keyframe_points.insert(frame_base + frame, value)
            point.interpolation = 'LINEAR'
        if scale:
          for i, value in enumerate(scale):
            point = curves[i + 3].keyframe_points.insert(frame_base + frame, value)
            point.interpolation = 'LINEAR'
        if pos:
          for i, value in enumerate(pos):
            point = curves[i + 6].keyframe_points.insert(frame_base + frame, value)
            point.interpolation = 'LINEAR'
      for index in range(len(objects)):
        if index in active:
          continue
        _, curves = get_object_curves(index)
        for axis in range(3):
          points = curves[axis + 3].keyframe_points
          if len(points):
            points[-1].interpolation = 'CONSTANT'
          point = points.insert(frame_base + frame, 0.0)
          point.interpolation = 'CONSTANT'


def load(context, filepath):
  try:
    AnmParser().parse(filepath)
  except (AnmImportError, OSError, ValueError, IndexError) as err:
    return 'CANCELLED', str(err)
  return 'FINISHED', ''

import bpy
import math
import mathutils
import os
from .readutil import readutil


class AncImportError(Exception):
  pass


class AncParser:
  def __init__(self):
    self.basename = ''

  def parse(self, filepath):
    self.basename = os.path.splitext(os.path.basename(filepath))[0]
    f = readutil.BinaryFileReader(filepath)
    f.seek(0x4)
    frame_count = f.read_uint16()
    frame_base = bpy.context.scene.frame_current
    camera_obj, parent_obj, target_obj = self.build_camera_objects()
    camera = camera_obj.data

    for item in (camera, camera_obj, parent_obj, target_obj):
      if not item.animation_data:
        item.animation_data_create()
      item.animation_data.action = bpy.data.actions.new(f'{self.basename}_ANC')

    parent_curves = [parent_obj.animation_data.action.fcurves.new(
      'location', index=i) for i in range(3)]
    target_curves = [target_obj.animation_data.action.fcurves.new(
      'location', index=i) for i in range(3)]
    tilt_curve = camera_obj.animation_data.action.fcurves.new('rotation_euler', index=2)
    lens_curve = camera.animation_data.action.fcurves.new('lens')

    def add_key(curve, frame, value):
      point = curve.keyframe_points.insert(frame, value)
      point.interpolation = 'LINEAR'

    for frame in range(frame_count):
      values = f.read_nint16(8)
      vpx, vpy, vpz = [v / 0x800 for v in values[:3]]
      vrx, vry, vrz = [v / 0x800 for v in values[3:6]]
      rz = values[6] / 0x168 + math.pi / 2
      fov = values[7] * 0x168 / 0x1000
      focal = camera.sensor_width * 0.37044 / math.tan(math.radians(fov / 2.0))
      for curve, value in zip(parent_curves, (vpx, vpy, vpz)):
        add_key(curve, frame_base + frame, value)
      for curve, value in zip(target_curves, (vrx, vry, vrz)):
        add_key(curve, frame_base + frame, value)
      add_key(tilt_curve, frame_base + frame, rz)
      add_key(lens_curve, frame_base + frame, focal)

  def build_camera_objects(self):
    camera_data = bpy.data.cameras.new(f'{self.basename}_Camera')
    camera_obj = bpy.data.objects.new(f'{self.basename}_Camera', camera_data)
    camera_data.display_size = 0.1
    bpy.context.scene.collection.objects.link(camera_obj)
    parent = bpy.data.objects.new(f'{self.basename}_CameraParent', None)
    parent.empty_display_type = 'PLAIN_AXES'
    parent.empty_display_size = 0.01
    camera_obj.parent = parent
    bpy.context.scene.collection.objects.link(parent)
    target = bpy.data.objects.new(f'{self.basename}_CameraTarget', None)
    target.empty_display_type = 'PLAIN_AXES'
    target.empty_display_size = 0.01
    bpy.context.scene.collection.objects.link(target)
    constraint = parent.constraints.new(type='TRACK_TO')
    constraint.target = target
    constraint.track_axis = 'TRACK_NEGATIVE_Z'
    constraint.up_axis = 'UP_Y'
    return camera_obj, parent, target


def load(context, filepath):
  try:
    AncParser().parse(filepath)
  except (AncImportError, OSError, ValueError, IndexError, ZeroDivisionError) as err:
    return 'CANCELLED', str(err)
  return 'FINISHED', ''

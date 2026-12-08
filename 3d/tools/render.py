#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 LiubomyrPater
"""Render an STL/STEP file to a PNG (isometric view + edges), offscreen.

usage: render.py model.stl|model.step out.png [--view iso|front|top|right] [--size 1000x800]
"""
import argparse, sys
import vtk

p = argparse.ArgumentParser()
p.add_argument("model")
p.add_argument("png")
p.add_argument("--view", default="iso", choices=["iso", "front", "top", "right", "back"])
p.add_argument("--size", default="1000x800")
a = p.parse_args()

stl = a.model
if a.model.lower().endswith((".step", ".stp")):
    from build123d import import_step, export_stl
    stl = a.png + ".tmp.stl"
    export_stl(import_step(a.model), stl, tolerance=0.01, angular_tolerance=0.1)

reader = vtk.vtkSTLReader()
reader.SetFileName(stl)
normals = vtk.vtkPolyDataNormals()
normals.SetInputConnection(reader.GetOutputPort())
normals.SetFeatureAngle(30)
normals.SplittingOn()

mapper = vtk.vtkPolyDataMapper()
mapper.SetInputConnection(normals.GetOutputPort())
actor = vtk.vtkActor()
actor.SetMapper(mapper)
actor.GetProperty().SetColor(0.85, 0.6, 0.25)
actor.GetProperty().SetSpecular(0.2)

edges = vtk.vtkFeatureEdges()
edges.SetInputConnection(reader.GetOutputPort())
edges.BoundaryEdgesOff(); edges.ManifoldEdgesOff(); edges.NonManifoldEdgesOff()
edges.FeatureEdgesOn(); edges.SetFeatureAngle(40)
emapper = vtk.vtkPolyDataMapper()
emapper.SetInputConnection(edges.GetOutputPort())
emapper.ScalarVisibilityOff()
eactor = vtk.vtkActor()
eactor.SetMapper(emapper)
eactor.GetProperty().SetColor(0.15, 0.15, 0.15)
eactor.GetProperty().SetLineWidth(1.5)

ren = vtk.vtkRenderer()
ren.AddActor(actor); ren.AddActor(eactor)
ren.SetBackground(1, 1, 1)
w, h = map(int, a.size.split("x"))
win = vtk.vtkRenderWindow()
win.SetOffScreenRendering(1)
win.AddRenderer(ren)
win.SetSize(w, h)

cam = ren.GetActiveCamera()
views = {"iso": (1, -1, 0.8), "front": (0, -1, 0), "back": (0, 1, 0),
         "top": (0, 0, 1), "right": (1, 0, 0)}
x, y, z = views[a.view]
cam.SetPosition(x, y, z); cam.SetFocalPoint(0, 0, 0)
cam.SetViewUp((0, 1, 0) if a.view == "top" else (0, 0, 1))
ren.ResetCamera(); cam.Zoom(1.2)

win.Render()
w2i = vtk.vtkWindowToImageFilter(); w2i.SetInput(win); w2i.Update()
out = vtk.vtkPNGWriter(); out.SetFileName(a.png)
out.SetInputConnection(w2i.GetOutputPort()); out.Write()
print("wrote", a.png)

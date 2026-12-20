"""Calibrate preview JPEGs using a 9x6 inner-corner checkerboard."""
import argparse, glob, json
from pathlib import Path
import cv2
import numpy as np


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('images', help='Glob of original JPEG images')
    p.add_argument('--square-mm', type=float, default=25)
    p.add_argument('--output', default='pinhole_trial.json')
    a=p.parse_args()
    if a.square_mm<=0: p.error('square size must be positive')
    obj=np.zeros((54,3),np.float32)
    obj[:,:2]=np.mgrid[0:9,0:6].T.reshape(-1,2)*a.square_mm
    objects, points=[],[]
    size=None
    for name in sorted(glob.glob(a.images)):
        im=cv2.imread(name,cv2.IMREAD_GRAYSCALE)
        if im is None: continue
        current=im.shape[::-1]
        if size is None: size=current
        if current!=size: raise ValueError('Mixed image resolutions')
        ok,corners=cv2.findChessboardCornersSB(im,(9,6))
        if ok: objects.append(obj.copy()); points.append(corners)
        print(name,ok)
    if len(points)<15: raise SystemExit('Need at least 15 successful views with varied poses')
    rms,K,D,_,_=cv2.calibrateCamera(objects,points,size,None,None)
    result=dict(model='pinhole',width=size[0],height=size[1],camera_matrix=K.tolist(),distortion_coefficients=D.ravel().tolist(),reprojection_rmse_px=float(rms),views=len(points))
    with Path(a.output).open('x', encoding='utf-8') as out:
        json.dump(result, out, indent=2)
    print('Training reprojection RMS:',rms,'px; validate on independent images')

if __name__=='__main__': main()

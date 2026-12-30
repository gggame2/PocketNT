# Detect the outline only. Never decode or upload the login code.
import cv2, sys
im = cv2.imread("screen.bmp")
if im is None:
    sys.exit(1)
found, corners = cv2.QRCodeDetector().detect(im)
if found:
    x,y,w,h=cv2.boundingRect(corners)
    print("QR detected", x,y,w,h)
    cv2.rectangle(im,(x-15,y-15),(x+w+15,y+h+15),(128,128,128),-1)
    cv2.imwrite("results/login-masked.png", im)
else:
    cv2.imwrite("results/"+sys.argv[1]+"-preview.png",cv2.resize(im,(128,80),interpolation=cv2.INTER_AREA))
sys.exit(0 if found else 1)

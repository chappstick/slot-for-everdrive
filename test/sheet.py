import sys
from PIL import Image
n=sys.argv[2:];c=min(4,len(n));r=(len(n)+c-1)//c;o=Image.new('RGB',(244*c,164*r),(255,0,255))
for k,x in enumerate(n):o.paste(Image.open(x+'.ppm'),(244*(k%c)+2,164*(k//c)+2))
o.resize((o.width*2,o.height*2),0).save(sys.argv[1])

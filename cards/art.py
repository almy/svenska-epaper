"""Monochrome scene drawings on a 48 by 36 grid."""
from pathlib import Path

from PIL import Image, ImageDraw, ImageOps

ICONS = Path(__file__).resolve().parent / 'icons'


def scene(name):
    if name in ('umbrella', 'train'):
        return ImageOps.invert(Image.open(ICONS / (name+'.png')).convert('L'))
    im = Image.new('L', (192,144))
    d = ImageDraw.Draw(im)

    def point(x,y):
        return round(4*x),round(4*y)

    def line(*coords, w=2, color=255):
        d.line([point(x,y) for x,y in zip(coords[::2],coords[1::2])], color, round(4*w), joint='curve')

    def box(x,y,r,b,rad=2,fill=0):
        d.rounded_rectangle([point(x,y),point(r,b)],radius=4*rad,fill=fill,outline=255,width=8)

    def oval(x,y,r,h=None,fill=0):
        h = h or r
        d.ellipse([point(x-r,y-h),point(x+r,y+h)],fill,255,8)

    def dot(x,y,r=1.5):
        oval(x,y,r,fill=255)

    def tick(x,y):
        line(x-5,y,x-1,y+4,x+6,y-4,w=2.6)

    def cross(x,y,r=5):
        line(x-r,y-r,x+r,y+r,w=2.6)
        line(x-r,y+r,x+r,y-r,w=2.6)

    def clock(x,y,r):
        oval(x,y,r)
        line(x,y-r+3,x,y,x+4,y+2)

    def shine(x,y):
        line(x-3,y,x+3,y)
        line(x,y-3,x,y+3)

    def cloud():
        line(8,18,5,17,4,14,6,11,10,10,12,6,16,4,21,4,25,7,27,11,31,11,34,14,33,17,30,18,8,18)

    def rain():
        for x in (10,19,28,37):
            line(x,2,x-3,8)

    def envelope(x,y,w,h):
        box(x,y,x+w,y+h)
        line(x+1,y+2,x+w/2,y+h*.59,x+w-1,y+2)

    def arrow(x,y):
        line(x,y,x+15,y)
        line(x+10,y-5,x+15,y,x+10,y+5)

    def case():
        box(17,4,30,12)
        box(6,10,41,31,3)
        line(7,19,40,19)
        box(21,17,26,22,1,255)

    def bubble(x,y):
        box(x,y,x+26,y+18,5)
        line(x+6,y+17,x+5,y+23,x+13,y+17)
        line(x+7,y+17,x+11,y+17,w=2,color=0)

    def phone():
        box(10,2,29,34,4)
        line(16,6,23,6)
        dot(19,30)

    if name == 'bus_clock':
        box(3,8,32,29,4)
        box(7,12,28,21)
        line(17,12,17,21)
        for x in (9,26):
            dot(x,25)
            box(x-2,28,x+2,33,1,255)
        clock(35,12,10)
    elif name == 'spill':
        line(5,12,18,3,30,19,15,29,5,12)
        line(15,29,30,19,w=4)
        line(8,19,3,22,6,27,12,25)
        line(28,21,35,24,38,29,w=3)
        oval(35,31,10,2,255)
        dot(41,22)
        line(30,6,34,2)
        line(34,12,40,10)
    elif name == 'quiet':
        line(4,13,11,13,22,5,22,31,11,23,4,23,4,13)
        line(11,14,11,22)
        line(27,13,30,18,27,23)
        for x in (35,40,45): dot(x,18,1)
    elif name == 'battery':
        box(3,9,40,28,3)
        box(40,15,45,22,1,255)
        box(7,13,12,24,1,255)
        line(25,13,25,20,w=3)
        dot(25,24)
    elif name == 'wallet':
        for y in (25,20,15,10):
            box(2,y,16,y+6,2)
        oval(9,10,7,3)
        box(21,13,45,31,3)
        line(22,14,38,6,41,13)
        box(35,19,46,25)
        dot(39,22,1)
    elif name == 'briefcase':
        case()
        line(7,33,41,2,w=5,color=0)
        line(7,33,41,2,w=2.7)
    elif name == 'bike':
        rain()
        oval(10,26,8)
        oval(38,26,8)
        line(10,26,18,15,24,26,10,26)
        line(24,26,33,15,18,15,16,12)
        line(12,12,19,12)
        line(38,26,31,11,38,11)
    elif name == 'pizza':
        oval(20,18,16)
        line(20,18,32,4,43,11,43,22,20,18,31,9,w=5,color=0)
        line(31,7,20,18,36,19)
        line(28,15,40,4,44,9,46,16,28,15)
        line(20,18,5,18)
        line(20,18,20,34)
        for x,y in [(14,11),(12,24),(27,26),(38,12)]: dot(x,y,2)
    elif name == 'shop':
        box(4,11,32,32,1)
        box(9,19,18,32,1)
        line(2,14,6,5,30,5,34,14,2,14)
        for x in (10,18,26): line(x,6,x,14,w=3)
        clock(36,21,10)
        line(36,15,36,21,31,18)
        line(38,22,41,24,w=3,color=0)
    elif name == 'plane':
        line(3,20,15,16,14,4,18,3,25,13,39,9,44,11,42,15,29,20,28,31,24,33,20,23,9,26,3,20)
        cross(39,26)
    elif name == 'sun':
        oval(24,18,9)
        for xy in [(24,2,24,6),(24,30,24,34),(8,18,12,18),(36,18,40,18),(12,6,16,10),(32,26,36,30),(12,30,16,26),(32,10,36,6)]:
            line(*xy,w=2.5)
    elif name in ('calendar_arrow','calendar_tick'):
        box(5,6,36,32,3)
        line(5,13,35,13)
        for x in (12,28): line(x,2,x,9,w=3)
        for x in (12,20):
            for y in (19,26): dot(x,y,1.6)
        box(25,16,46,31,4)
        if name=='calendar_tick': tick(35,23)
        else: arrow(28,23)
    elif name == 'bulb':
        oval(24,14,11)
        box(19,23,29,30,1)
        line(21,33,27,33)
        line(20,14,24,19,28,14)
        for turn in (-1,1):
            line(24+14*turn,14,24+19*turn,14)
            line(24+12*turn,5,24+15*turn,2)
    elif name == 'score':
        box(2,7,46,30)
        line(10,16,14,12,14,25)
        dot(22,15)
        dot(22,22)
        oval(33,19,5,7)
        line(9,3,9,9,w=3)
        line(39,3,39,9,w=3)
    elif name == 'timer':
        clock(27,20,13)
        line(23,3,31,3,w=3)
        line(27,3,27,7)
        line(36,11,40,6,w=3)
        for x,y in [(4,13),(1,19),(5,25)]: line(x,y,12,y)
    elif name == 'weather':
        oval(34,12,8)
        line(34,1,34,4)
        line(43,12,47,12)
        line(41,5,44,2)
        d.polygon([(24*4,9*4),(29*4,12*4),(34*4,15*4),(31*4,18*4),(20*4,17*4)],0)
        cloud()
        for x in (12,21,30): line(x,22,x-4,30)
    elif name == 'price':
        line(4,6,21,4,43,24,31,34,5,19,4,6)
        oval(11,11,3)
        line(23,17,26,14,31,15,32,19,27,21,26,23)
        dot(25,27)
    elif name == 'party':
        line(3,31,11,11,24,26,3,31)
        line(8,20,15,28)
        line(18,12,21,5,26,4,28,7,25,10)
        line(25,18,31,14,37,15,39,19,44,17)
        shine(38,6)
        shine(32,28)
        dot(7,5)
        dot(43,25)
    elif name == 'apple':
        line(24,12,17,9,11,11,9,18,12,26,17,32,24,31,30,32,36,25,38,16,34,10,29,9,24,12)
        line(24,12,22,4)
        line(24,9,28,3,35,3,31,8,24,9)
        line(14,19,15,15,18,14)
    elif name == 'ticket':
        line(3,7,44,7,44,14,40,18,44,22,44,29,3,29,3,22,7,18,3,14,3,7)
        for y in (9,15,21,27): line(32,y,32,y+2)
        tick(19,18)
    elif name == 'moving':
        box(3,14,24,32,1)
        box(24,20,43,32,1)
        line(14,14,14,21,w=4)
        line(33,20,33,25,w=4)
        arrow(23,9)
    elif name in ('phone','missed_call'):
        phone()
        if name=='phone':
            line(34,11,38,15,38,20,34,24)
            line(38,6,44,13,44,21,38,29)
            line(14,15,21,21,25,17)
        else:
            cross(38,16)
            line(14,20,17,16,22,16,25,20,w=3)
    elif name == 'alarm':
        clock(24,21,12)
        line(16,30,12,34)
        line(32,30,36,34)
        line(7,12,6,7,11,3,16,4,7,12)
        line(41,12,42,7,37,3,32,4,41,12)
        line(24,2,24,6)
    elif name == 'chair':
        box(12,3,36,17,5)
        box(8,19,40,25,2)
        for x in (13,35): line(x,25,x,33,w=3)
        line(24,6,24,13)
    elif name == 'coat':
        line(17,4,7,10,3,26,10,28,14,18,14,33,34,33,34,18,38,28,45,26,41,10,31,4,17,4)
        line(17,4,24,13,31,4)
        line(24,13,24,33)
        line(17,23,20,20)
        line(31,23,28,20)
    elif name == 'letters':
        for i in range(3): envelope(3+i*8,3+i*7,25,16)
    elif name == 'milk':
        line(11,11,16,4,30,4,36,11,36,32,11,32,11,11,36,11)
        line(30,4,25,11,25,32)
        oval(18,21,4,5,255)
        shine(41,7)
    elif name == 'hourglass':
        for y in (3,32): line(10,y,38,y,w=3)
        line(14,4,15,11,30,24,33,31)
        line(34,4,33,11,18,24,15,31)
        line(18,10,30,10,24,15,18,10)
        line(18,29,24,25,30,29)
    elif name in ('agree','chat'):
        bubble(2,3)
        bubble(19,11)
        if name=='agree':
            tick(12,11)
            tick(32,20)
        else:
            for x in (8,13,18): dot(x,10)
            line(28,18,30,15,35,15,36,18,32,21)
            dot(32,25)
    elif name == 'key':
        oval(13,13,10)
        oval(11,11,3)
        line(20,20,39,31,w=4)
        line(30,25,33,20,w=3)
        line(36,29,40,23,w=3)
        shine(33,8)
    elif name == 'search':
        oval(19,14,12)
        line(28,23,40,33,w=5)
        line(13,13,15,9,19,8)
    elif name == 'eye':
        line(2,18,10,10,17,7,24,6,31,7,38,10,46,18,38,26,31,29,24,30,17,29,10,26,2,18)
        oval(24,18,10)
        dot(24,18,5)
        d.ellipse((88,53,102,67),0)
    elif name == 'plate':
        oval(24,18,14)
        oval(24,18,10)
        line(5,5,5,31)
        line(2,5,2,13,8,13,8,5)
        line(43,5,43,31,w=3)
        line(43,5,40,15,43,17)
    elif name == 'mailbox':
        box(6,10,38,26,6)
        line(6,22,6,27,38,27,38,21)
        line(18,26,18,16,15,11)
        line(24,27,24,34,w=4)
        line(28,19,28,3,39,3,39,8,28,8)
    elif name == 'suitcase':
        case()
        for x in (13,34): line(x,11,x,30,w=3)
        line(19,25,24,22,28,25)
    elif name == 'reply':
        envelope(3,10,33,23)
        oval(36,11,10)
        tick(36,11)
    elif name == 'smile':
        oval(24,18,15)
        for x in (19,29): dot(x,14,1.7)
        line(17,21,20,25,24,26,28,25,31,21)
    elif name == 'snow':
        cloud()
        for x,y in [(10,26),(22,30),(34,25),(42,12)]: shine(x,y)
    elif name == 'cake':
        line(3,18,23,9,32,18,32,31,3,31,3,18,32,18)
        line(3,25,32,25)
        dot(20,11,4)
        line(20,10,23,4)
        cross(40,10,4)
    elif name == 'sprout':
        line(6,32,42,32)
        line(24,31,24,15,29,7,40,4,38,13,31,17,24,17)
        line(23,24,14,23,9,19,7,12,15,13,21,17,23,24)
    elif name == 'map':
        line(24,32,15,20,12,13,14,7,19,3,28,3,34,7,36,13,34,20,24,32)
        tick(24,13)
        line(9,32,16,32)
        line(32,32,39,32)
    elif name == 'decline':
        case()
        oval(36,23,11)
        cross(36,23)
    elif name == 'laptop':
        box(6,4,41,27,2)
        line(6,26,2,31,46,31,41,26)
        clock(24,16,8)
    elif name == 'unlock':
        line(16,17,16,9,19,4,26,3,31,6,32,10,w=3)
        box(10,16,38,33,3)
        dot(24,23,2.5)
        line(24,23,24,29)
        shine(40,10)
    elif name == 'fork':
        line(24,33,24,19,9,5,w=3)
        line(9,15,9,5,19,5)
        line(24,19,39,5,w=3)
        line(29,5,39,5,39,15)
        line(3,31,9,26,14,31)
    else:
        raise ValueError(name)
    return im

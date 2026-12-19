from pathlib import Path
import re
from reportlab.pdfgen.canvas import Canvas
from reportlab.lib.pagesizes import A4
from reportlab.lib.colors import HexColor as color
from reportlab.platypus import Paragraph,Table,TableStyle
from reportlab.lib.styles import ParagraphStyle
from xml.sax.saxutils import escape
from urllib.parse import unquote
import pypdfium2 as pdf
from PIL import Image
s=Path('docs/Manual.md').read_text()
print('missing links',[u for u in re.findall(r'\]\((.*?)\)',s) if not (Path('docs')/unquote(u)).exists()])
c=Canvas('docs/PS01-manual.pdf',pagesize=A4)
c.setTitle('AutoGrip PS01 | Engineering manual')
c.setAuthor('Team Maverick | Team 18 | SSN College of Engineering')
w,h=A4;left=44;span=w-88
navy='#132E43';teal='#006E67';dark='#213E50'
def label(x,y,t,n=10,col=navy):
 c.setFillColor(color(col));c.setFont('Helvetica-Bold',n);c.drawString(x,y,t)
def para(t,n=11.4,b=False,col=dark):
 t=escape(re.sub(r'\[([^]]+)\]\([^)]+\)',r'\1',t))
 t=re.sub(r'\*\*(.+?)\*\*',r'<b>\1</b>',t)
 return Paragraph(t,ParagraphStyle('main',fontName='Helvetica-Bold' if b else 'Helvetica',fontSize=n,leading=n*1.39,textColor=color(col)))
for i,section in enumerate(re.split('(?m)^# ',s)[1:],1):
 lines=section.strip().splitlines();title=lines.pop(0)
 c.bookmarkPage(str(i));c.addOutlineEntry(title,str(i))
 label(left,799,'AUTOGRIP    /    PS01                                      ENGINEERING MANUAL',9,teal)
 label(w-96,799,'19 DEC 26',9,teal)
 c.setStrokeColor(color('#A4C5C6'));c.line(left,785,w-left,785);c.line(left,47,w-left,47)
 label(left,26,'PCB CUPID    /    HARDWARE HACKATHON 4.0',8,teal);label(w-86,26,'0%d   /   08'%i,9)
 label(left,747,title,25);y=726
 while lines:
  line=lines.pop(0)
  if not line:continue
  if line.startswith('## '):
   y-=20;label(left,y,line[3:],14,teal);y-=9;continue
  if line.startswith('!'):
   pair = [line, lines.pop(0)]
   for idx, entry in enumerate(pair):
    alt, path = re.match(r'!\[(.*?)\]\((.*?)\)',entry).groups()
    x = left + idx * (span+10)/2
    c.drawImage(str(Path('docs')/path),x,y-162,(span-10)/2,162,preserveAspectRatio=True)
    label(x,y-176,alt,8.5,teal)
   y-=181;continue
  if line.startswith('|'):
   rows=[line]
   while lines and lines[0].startswith('|'):rows.append(lines.pop(0))
   rows=[r.strip('|').split('|') for r in rows if not r.startswith('|---')]
   widths={1:[.24,.37,.39],2:[.15,.32,.53],3:[.52,.1,.38],4:[.29,.71],5:[.24,.76],6:[.16,.84] if len(rows[0])==2 else [.21,.41,.38],7:[.42,.29,.29],8:[.36,.64]}[i]
   if i==1 and len(rows[0])==2: widths=[.35,.65]
   item=Table([[para(cell.strip(),10.2,j==0 or k==0,'#FFFFFF' if j==0 else navy) for k,cell in enumerate(row)] for j,row in enumerate(rows)],[span*u for u in widths])
   item.setStyle(TableStyle([('BACKGROUND',(0,0),(-1,0),color(navy)),('ROWBACKGROUNDS',(0,1),(-1,-1),[color('#E9F4F3'),color('#F5F8FA')]),('VALIGN',(0,0),(-1,-1),'MIDDLE'),('TOPPADDING',(0,0),(-1,-1),5),('BOTTOMPADDING',(0,0),(-1,-1),5)]))
  else:item=para(line,10.8 if i in (1,3,7,8) else 11.4)
  y-=item.wrap(span,800)[1];item.drawOn(c,left,y);y-=9
 if i<7:
  label(left,73,['docs/Manual.md','hardware/pcb-v6/','mechanical/parallel-gripper/export/','mechanical/OmniGrip/   +   mechanical/drillholder.STL','firmware/   |   Open the .ino matching each folder name','firmware/PS01Controller/'][i-1],9,teal)
 print(i,round(y));c.showPage()
c.save()
from pypdf import PdfReader, PdfWriter
from io import BytesIO
archive=Path('EdgeImpulse/exports/autogrip-ps01-cpp-mcu-v1-impulse-#1.zip')
manual=Path('docs/PS01-manual.pdf')
writer=PdfWriter(clone_from=PdfReader(BytesIO(manual.read_bytes())))
writer.add_attachment(archive.name,archive.read_bytes())
buffer=BytesIO()
writer.write(buffer)
result=PdfReader(BytesIO(buffer.getvalue()))
assert result.attachments[archive.name][0]==archive.read_bytes()
assert len(result.pages)==8
manual.write_bytes(buffer.getvalue())
a=pdf.PdfDocument('docs/PS01-manual.pdf');out=Image.new('RGB',(800,570),'#ddd')
for i,page in enumerate(a):
 im=page.render(scale=.33).to_pil();out.paste(im,(i%4*200,i//4*285))
out.save('docs/checks/pages.png')

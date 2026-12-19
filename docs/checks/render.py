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
s=Path('docs/Manual.md').read_text(encoding='utf8')
website=re.search(r'\[Project website\]\((https://[^)]+)\)',s).group(1)
s=s.replace('[Project website]('+website+')','',1)
links=re.findall(r'^- \[(.*?)\]\((https://[^)]+)\)',s,re.M)
assert len(links)==12
s=re.sub(r'^\[YouTube demo\].*$', '',s, count=1, flags=re.M)
print('missing links',[u for u in re.findall(r'\]\((.*?)\)',s) if not u.startswith('https://') and not (Path('docs')/unquote(u)).exists()])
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
 label(left,26,'PCB CUPID    /    HARDWARE HACKATHON 4.0',8,teal);label(w-86,26,'%02d   /   11'%i,9)
 label(left,747,title,25);y=726
 label(left+194,26,website,8,teal)
 c.linkURL(website,(left+192,20,w-98,40),relative=0)
 if i==11:
  from reportlab.graphics.barcode import qr
  from reportlab.graphics.shapes import Drawing
  from reportlab.graphics import renderPDF
  label(left,706,'Scan a QR code or select a link to open it.',11,teal)
  for idx,(title,url) in enumerate(links):
   if idx<4:
    x=left+(idx%2)*260
    top=686-169*(idx//2)
    c.setFillColor(color('#E9F4F3'))
    c.roundRect(x,top-157,247,157,6,fill=1,stroke=0)
    drawing=Drawing(122,122)
    drawing.add(qr.QrCodeWidget(url,barWidth=122,barHeight=122))
    renderPDF.draw(drawing,c,x+62,top-126)
    c.setFont('Helvetica-Bold',12)
    c.setFillColor(color(teal))
    c.drawCentredString(x+123,top-142,title)
    c.linkURL(url,(x,top-157,x+247,top),relative=0)
   else:
    x=left+(idx%2)*260
    top=304-33*((idx-4)//2)
    label(x,top,title,11,teal)
    c.linkURL(url,(x,top-7,x+246,top+15),relative=0)
    c.line(x,top-8,x+240,top-8)
  label(left,334,'Source files and evidence',16)
  label(left,157,'About the FirmGen export',14)
  note=para(next(line for line in lines if line.startswith('The FirmGen')),10.5)
  _,nh=note.wrap(span,110)
  note.drawOn(c,left,143-nh)
  c.showPage()
  continue
 if i in (9,10):
  photos=re.findall(r'!\[(.*?)\]\((.*?)\)',section)
  for j,(alt,path) in enumerate(photos):
   if i==9:
    x,top,pw,ph=left,720-327*j,span,span*9/16
   else:
    pw=(span-20)/3
    x,top,ph=left+j*(pw+10),720,pw*16/9
   c.drawImage(str(Path("docs")/path),x,top-ph,pw,ph,preserveAspectRatio=True)
   label(x,top-ph-17,alt,9,teal)
  if i==10:
   note=para(lines[-1].strip() or section.strip().splitlines()[-1])
   _,nh=note.wrap(span,170)
   note.drawOn(c,left,372-nh)
   from reportlab.graphics.barcode import qr
   from reportlab.graphics.shapes import Drawing
   from reportlab.graphics import renderPDF
   widget=qr.QrCodeWidget(website,barWidth=122,barHeight=122)
   drawing=Drawing(122,122)
   drawing.add(widget)
   renderPDF.draw(drawing,c,left,112)
   label(left+136,194,'Explore AutoGrip online',18)
   label(left+136,168,'Scan or click to open the project website.',11,teal)
   c.linkURL(website,(left,110,w-left,238),relative=0)
  c.showPage()
  continue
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
 if i==1:
  for k,name in enumerate(['YouTube demo','Drive photos','GitHub','FirmGen review']):
   x=left+k*127
   label(x,71,name,10,teal)
   c.linkURL(links[k][1],(x,64,x+115,84),relative=0)
 if 1<i<7:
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
for page in [result.pages[0],result.pages[-1]]:
 urls={link.get_object()['/A']['/URI'] for link in page['/Annots']}
 assert all(url in urls for title,url in links[:4])
assert result.attachments[archive.name][0]==archive.read_bytes()
assert len(result.pages)==11
manual.write_bytes(buffer.getvalue())
a=pdf.PdfDocument('docs/PS01-manual.pdf');out=Image.new('RGB',(800,855),'#ddd')
for i,page in enumerate(a):
 im=page.render(scale=.33).to_pil();out.paste(im,(i%4*200,i//4*285))
out.save('docs/checks/pages.png')

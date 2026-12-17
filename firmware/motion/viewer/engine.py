"""
A tiny OpenGL "graphics engine" (fixed-function pipeline, like a graphics-course project):
window + camera + one light + a few primitives + on-screen text + screenshots.

Coordinates (OpenGL convention): X right, Y up, -Z into the screen.
"""

import pygame
from OpenGL.GL import (
    GL_AMBIENT, GL_AMBIENT_AND_DIFFUSE, GL_BLEND, GL_COLOR_BUFFER_BIT, GL_COLOR_MATERIAL, GL_DEPTH_BUFFER_BIT,
    GL_DEPTH_TEST, GL_DIFFUSE, GL_FRONT_AND_BACK, GL_LIGHT0, GL_LIGHTING, GL_LINES, GL_MODELVIEW, GL_NORMALIZE,
    GL_ONE_MINUS_SRC_ALPHA, GL_POSITION, GL_PROJECTION, GL_QUADS, GL_RGB, GL_RGBA, GL_SMOOTH, GL_SRC_ALPHA,
    GL_UNSIGNED_BYTE, glBegin, glBlendFunc, glClear, glClearColor, glColor3f, glColorMaterial, glDisable,
    glDrawPixels, glEnable, glEnd, glLightfv, glLineWidth, glLoadIdentity, glMatrixMode, glNormal3f, glPopMatrix,
    glPushMatrix, glReadPixels, glRotatef, glShadeModel, glTranslatef, glVertex3f, glViewport, glWindowPos2d,
)
from OpenGL.GLU import gluCylinder, gluDisk, gluLookAt, gluNewQuadric, gluPerspective, gluSphere


class Engine:
    def __init__(self, width=1100, height=720, title="Motion viewer"):
        pygame.init()
        pygame.display.set_caption(title)
        self.width, self.height = width, height
        pygame.display.set_mode((width, height), pygame.DOUBLEBUF | pygame.OPENGL)
        self.font = pygame.font.SysFont("dejavusansmono,monospace", 17)
        self.big_font = pygame.font.SysFont("dejavusans,sans", 30, bold=True)
        self.quadric = gluNewQuadric()

        glViewport(0, 0, width, height)
        glEnable(GL_DEPTH_TEST)
        glShadeModel(GL_SMOOTH)
        glEnable(GL_NORMALIZE)                       # keep lighting right after scaling
        glEnable(GL_LIGHTING)
        glEnable(GL_LIGHT0)
        glLightfv(GL_LIGHT0, GL_AMBIENT, (0.35, 0.35, 0.38, 1.0))
        glLightfv(GL_LIGHT0, GL_DIFFUSE, (0.85, 0.85, 0.8, 1.0))
        glEnable(GL_COLOR_MATERIAL)                  # glColor sets the material colour
        glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE)

    # ---- frame -----------------------------------------------------------------
    def begin_frame(self, eye, target=(0, 0, 0), up=(0, 1, 0), background=(0.10, 0.11, 0.14)):
        glClearColor(*background, 1.0)
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT)
        glMatrixMode(GL_PROJECTION)                  # camera lens: 45 degree field of view
        glLoadIdentity()
        gluPerspective(45.0, self.width / self.height, 0.1, 100.0)
        glMatrixMode(GL_MODELVIEW)                   # camera position
        glLoadIdentity()
        gluLookAt(*eye, *target, *up)
        # A directional light from the upper left front (w = 0 means "direction"), fixed in the world
        glLightfv(GL_LIGHT0, GL_POSITION, (-0.4, 1.0, 0.6, 0.0))

    def end_frame(self):
        pygame.display.flip()

    # ---- primitives (all centred on the current origin) -------------------------
    def draw_box(self, sx, sy, sz, colors):
        """Box of size sx * sy * sz. colors = dict with keys top/bottom/front/back/left/right
        (front = -Z, the direction the device's X arrow points)."""
        x, y, z = sx / 2, sy / 2, sz / 2
        faces = {
            "top":    ((0, 1, 0), [(-x, y, -z), (-x, y, z), (x, y, z), (x, y, -z)]),
            "bottom": ((0, -1, 0), [(-x, -y, -z), (x, -y, -z), (x, -y, z), (-x, -y, z)]),
            "front":  ((0, 0, -1), [(-x, -y, -z), (-x, y, -z), (x, y, -z), (x, -y, -z)]),
            "back":   ((0, 0, 1), [(-x, -y, z), (x, -y, z), (x, y, z), (-x, y, z)]),
            "left":   ((-1, 0, 0), [(-x, -y, -z), (-x, -y, z), (-x, y, z), (-x, y, -z)]),
            "right":  ((1, 0, 0), [(x, -y, -z), (x, y, -z), (x, y, z), (x, -y, z)]),
        }
        glBegin(GL_QUADS)
        for name, (normal, corners) in faces.items():
            glColor3f(*colors.get(name, (0.6, 0.6, 0.6)))
            glNormal3f(*normal)
            for c in corners:
                glVertex3f(*c)
        glEnd()

    def draw_sphere(self, radius, color):
        glColor3f(*color)
        gluSphere(self.quadric, radius, 32, 16)

    def draw_disc(self, radius, color, y=0.0):
        """Flat disc lying on the XZ plane (facing up)."""
        glPushMatrix()
        glTranslatef(0, y, 0)
        glRotatef(-90, 1, 0, 0)                      # gluDisk is drawn on XY: turn it to lie flat
        glColor3f(*color)
        glNormal3f(0, 0, 1)
        gluDisk(self.quadric, 0, radius, 32, 1)
        glPopMatrix()

    def draw_arrow(self, length, radius, color):
        """Arrow from the origin along -Z (the 'forward' direction)."""
        glPushMatrix()
        glColor3f(*color)
        glRotatef(180, 0, 1, 0)                      # gluCylinder points along +Z: turn to -Z
        gluCylinder(self.quadric, radius, radius, length * 0.75, 16, 1)
        glTranslatef(0, 0, length * 0.75)
        gluCylinder(self.quadric, radius * 2.5, 0, length * 0.25, 16, 1)
        glPopMatrix()

    def draw_grid(self, size, step, y, color=(0.35, 0.37, 0.42)):
        glDisable(GL_LIGHTING)
        glLineWidth(1.0)
        glColor3f(*color)
        glBegin(GL_LINES)
        n = int(size / step)
        for i in range(-n, n + 1):
            glVertex3f(i * step, y, -size)
            glVertex3f(i * step, y, size)
            glVertex3f(-size, y, i * step)
            glVertex3f(size, y, i * step)
        glEnd()
        glEnable(GL_LIGHTING)

    def draw_axes(self, length):
        """World axes: red = X, green = Y (up), blue = -Z (forward)."""
        glDisable(GL_LIGHTING)
        glLineWidth(3.0)
        glBegin(GL_LINES)
        for color, end in (((1, 0.3, 0.3), (length, 0, 0)), ((0.3, 1, 0.3), (0, length, 0)),
                           ((0.4, 0.6, 1), (0, 0, -length))):
            glColor3f(*color)
            glVertex3f(0, 0, 0)
            glVertex3f(*end)
        glEnd()
        glEnable(GL_LIGHTING)

    # ---- 2D text over the 3D picture (HUD) ---------------------------------------
    def draw_text(self, text, x, y, color=(230, 230, 230), big=False):
        """Text with its top-left corner at pixel (x, y), measured from the top of the window."""
        font = self.big_font if big else self.font
        surface = font.render(text, True, color)
        data = pygame.image.tostring(surface, "RGBA", True)
        glDisable(GL_DEPTH_TEST)
        glDisable(GL_LIGHTING)
        glEnable(GL_BLEND)
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA)
        glWindowPos2d(x, self.height - y - surface.get_height())
        glDrawPixels(surface.get_width(), surface.get_height(), GL_RGBA, GL_UNSIGNED_BYTE, data)
        glDisable(GL_BLEND)
        glEnable(GL_LIGHTING)
        glEnable(GL_DEPTH_TEST)
        return surface.get_height()

    def draw_text_lines(self, lines, x=14, y=12, color=(230, 230, 230)):
        for line in lines:
            y += self.draw_text(line, x, y, color) + 3

    # ---- testing -----------------------------------------------------------------
    def screenshot(self, path):
        data = glReadPixels(0, 0, self.width, self.height, GL_RGB, GL_UNSIGNED_BYTE)
        image = pygame.image.fromstring(data, (self.width, self.height), "RGB", True)
        pygame.image.save(image, path)

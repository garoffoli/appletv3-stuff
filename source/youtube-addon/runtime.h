/* The little of the Objective-C runtime the add-ons need, declared here because they are built on the Apple TV with
 * gcc 4.2 and no SDK (see build.sh). */
typedef struct objc_object *id;
typedef struct objc_class *Class;
typedef struct objc_selector *SEL;
typedef struct objc_method *Method;
typedef void (*IMP)(void);
typedef struct { float x, y, w, h; } Rect;                 /* CGRect: CGFloat is float on armv7 */
typedef struct { unsigned int location, length; } Range;   /* NSRange */
typedef struct FILE FILE;

extern Class objc_getClass(const char *);
extern Class object_getClass(id);
extern Class objc_allocateClassPair(Class, const char *, unsigned long);
extern void objc_registerClassPair(Class);
extern signed char class_addMethod(Class, SEL, IMP, const char *);
extern Method class_getInstanceMethod(Class, SEL);
extern IMP class_getMethodImplementation(Class, SEL);
extern IMP method_getImplementation(Method);
extern IMP method_setImplementation(Method, IMP);
extern const char *method_getTypeEncoding(Method);
extern SEL sel_registerName(const char *);
extern id objc_msgSend(id, SEL, ...);
extern char *strstr(const char *, const char *);
extern int strcmp(const char *, const char *);
extern int strncmp(const char *, const char *, unsigned long);
extern unsigned long strlen(const char *);
extern char *strcpy(char *, const char *);
extern void *memcpy(void *, const void *, unsigned long);
extern FILE *fopen(const char *, const char *);
extern int fputs(const char *, FILE *);
extern int fclose(FILE *);

/* objc_msgSend through a pointer: gcc 4.2 turns a direct call through a cast into a trap. */
static void *volatile send = (void *)objc_msgSend;
#define S(n) sel_registerName(n)
#define CALL(type, args) ((type (*) args)send)
#define MSG(o, n) CALL(id, (id, SEL))((id)(o), S(n))
#define MSG1(o, n, a) CALL(id, (id, SEL, id))((id)(o), S(n), (id)(a))
#define CLS(n) ((id)objc_getClass(n))

static const char *utf8(id s) { return s ? CALL(const char *, (id, SEL))(s, S("UTF8String")) : 0; }
static id str(const char *c) { return CALL(id, (id, SEL, const char *))(CLS("NSString"), S("stringWithUTF8String:"), c); }

static void note(const char *file, const char *text)
{
	FILE *f = fopen(file, "a");
	if(f) { fputs(text, f); fclose(f); }
}

/* Replaces a method in class c only: added when c merely inherits it. Returns the one before, 0 when there is none. */
static IMP hook(Class c, const char *name, IMP mine)
{
	Method m = c ? class_getInstanceMethod(c, S(name)) : 0;
	IMP old;
	if(!m) return 0;
	old = method_getImplementation(m);
	if(!class_addMethod(c, S(name), mine, method_getTypeEncoding(m))) method_setImplementation(m, mine);
	return old;
}

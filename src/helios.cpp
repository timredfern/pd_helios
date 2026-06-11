/*
 * pd_helios
 * © 2019-2026 Tim Redfern
 * licenced under the LGPL v3.0
 * see LICENSE
 *
 * Two Pd classes:
 *   [helios]    - float coordinates (-1.0 to 1.0), origin at centre
 *   [helios_12] - legacy 12-bit integer coordinates (0-4095), centre at 2048
 */

extern "C" {
	void helios_setup(void);
}

#include "m_pd.h"
#include "pd_helios.h"

using namespace std;

template<typename T>
static T clamp_val(T v, T lo, T hi) {
	return v < lo ? lo : (v > hi ? hi : v);
}

// --- Shared struct for both classes ---

typedef struct _helios {
	t_object  x_obj;
	Helios *helios;
	t_outlet *f_out;
} t_helios;

// --- Shared message handlers (used by both classes) ---

static void redraw(t_helios *x) {
	int num_drawn = x->helios->draw();
	outlet_float(x->f_out, (float)num_drawn);
}

static void intensity_set(t_helios *x, t_floatarg f) {
	x->helios->set_intensity(clamp_val((int)f, 0, 255));
	redraw(x);
}

static void maxangle_set(t_helios *x, t_floatarg f) {
	x->helios->set_maxangle(clamp_val(f, 0.0f, 90.0f));
	redraw(x);
}

static void subdivide_set(t_helios *x, t_floatarg f) {
	x->helios->set_subdivide(clamp_val((int)f, 1, 255));
	redraw(x);
}

static void blanknum_set(t_helios *x, t_floatarg f) {
	x->helios->set_blanknum(clamp_val((int)f, 0, 255));
	redraw(x);
}

static void pps_set(t_helios *x, t_floatarg f) {
	x->helios->set_pts(clamp_val((int)f, HELIOS_MIN_PPS, (int)HELIOS_MAX_PPS));
	redraw(x);
}

static void rescan(t_helios *x) {
	int n = x->helios->rescan();
	post("pd_helios: %d device(s) found", n);
}

static void helios_bang(t_helios *x) {
	redraw(x);
}

static void helios_free(t_helios *x) {
	delete x->helios;
}

// --- Helper: register shared methods on a class ---

static void register_shared_methods(t_class *c) {
	class_addbang(c, helios_bang);
	class_addmethod(c, (t_method)intensity_set, gensym("intensity"), A_DEFFLOAT, 0);
	class_addmethod(c, (t_method)maxangle_set, gensym("maxangle"), A_DEFFLOAT, 0);
	class_addmethod(c, (t_method)subdivide_set, gensym("subdivide"), A_DEFFLOAT, 0);
	class_addmethod(c, (t_method)blanknum_set, gensym("blanknum"), A_DEFFLOAT, 0);
	class_addmethod(c, (t_method)pps_set, gensym("pps"), A_DEFFLOAT, 0);
	class_addmethod(c, (t_method)rescan, gensym("rescan"), A_NULL, 0);
}

// =====================================================================
// [helios] — float coordinates (-1.0 to 1.0)
// =====================================================================

static t_class *helios_class;

static void helios_list(t_helios *x, t_symbol *s, int argc, t_atom *argv) {
	if (argc == 1) {
		x->helios->set_enabled(atom_getint(&argv[0]));
		if (atom_getint(&argv[0])) {
			redraw(x);
		}
		return;
	}

	std::vector<point> points;
	for (int i = 0; i < argc / 5; i++) {
		points.push_back(point(
			atom_getfloat(&argv[i * 5]),
			atom_getfloat(&argv[i * 5 + 1]),
			(uint8_t)atom_getfloat(&argv[i * 5 + 2]),
			(uint8_t)atom_getfloat(&argv[i * 5 + 3]),
			(uint8_t)atom_getfloat(&argv[i * 5 + 4])
		));
	}

	int num_drawn = x->helios->draw(points);
	outlet_float(x->f_out, (float)num_drawn);
}

static void helios_centre(t_helios *x, t_floatarg fx, t_floatarg fy) {
	x->helios->set_centre(point(fx, fy));
}

static void *helios_new(t_symbol *s, int argc, t_atom *argv) {
	t_helios *x = (t_helios *)pd_new(helios_class);

	int pps = 20000;
	if (argc >= 1)
		pps = atom_getint(argv);

	x->helios = new Helios(pps);
	x->f_out = outlet_new(&x->x_obj, &s_float);

	return (void *)x;
}

// =====================================================================
// [helios_12] — legacy 12-bit integer coordinates (0-4095)
// =====================================================================

static t_class *helios_12_class;

static void helios_12_list(t_helios *x, t_symbol *s, int argc, t_atom *argv) {
	if (argc == 1) {
		x->helios->set_enabled(atom_getint(&argv[0]));
		if (atom_getint(&argv[0])) {
			redraw(x);
		}
		return;
	}

	// Convert 12-bit integer coords to normalised floats
	std::vector<point> points;
	for (int i = 0; i < argc / 5; i++) {
		float x12 = atom_getfloat(&argv[i * 5]);
		float y12 = atom_getfloat(&argv[i * 5 + 1]);
		points.push_back(point(
			(x12 / 2048.0f) - 1.0f,
			(y12 / 2048.0f) - 1.0f,
			(uint8_t)atom_getfloat(&argv[i * 5 + 2]),
			(uint8_t)atom_getfloat(&argv[i * 5 + 3]),
			(uint8_t)atom_getfloat(&argv[i * 5 + 4])
		));
	}

	int num_drawn = x->helios->draw(points);
	outlet_float(x->f_out, (float)num_drawn);
}

static void helios_12_centre(t_helios *x, t_floatarg fx, t_floatarg fy) {
	// Convert 12-bit offset to normalised
	x->helios->set_centre(point(fx / 2048.0f, fy / 2048.0f));
}

static void *helios_12_new(t_symbol *s, int argc, t_atom *argv) {
	t_helios *x = (t_helios *)pd_new(helios_12_class);

	int pps = 20000;
	if (argc >= 1)
		pps = atom_getint(argv);

	x->helios = new Helios(pps);
	x->f_out = outlet_new(&x->x_obj, &s_float);

	return (void *)x;
}

// =====================================================================
// Setup — register both classes
// =====================================================================

void helios_setup(void) {

	post("pd_helios v%g (SDK v%d)", (float)HELIOS_VERSION, HELIOS_SDK_VERSION);

	// [helios] — float coords
	helios_class = class_new(gensym("helios"),
		(t_newmethod)helios_new,
		(t_method)helios_free,
		sizeof(t_helios),
		CLASS_DEFAULT,
		A_GIMME, 0);

	class_addlist(helios_class, helios_list);
	class_addmethod(helios_class,
		(t_method)helios_centre, gensym("centre"), A_DEFFLOAT, A_DEFFLOAT, 0);
	register_shared_methods(helios_class);
	class_sethelpsymbol(helios_class, gensym("help-helios"));

	// [helios_12] — legacy 12-bit coords
	helios_12_class = class_new(gensym("helios_12"),
		(t_newmethod)helios_12_new,
		(t_method)helios_free,
		sizeof(t_helios),
		CLASS_DEFAULT,
		A_GIMME, 0);

	class_addlist(helios_12_class, helios_12_list);
	class_addmethod(helios_12_class,
		(t_method)helios_12_centre, gensym("centre"), A_DEFFLOAT, A_DEFFLOAT, 0);
	register_shared_methods(helios_12_class);
	class_sethelpsymbol(helios_12_class, gensym("help-helios"));
}

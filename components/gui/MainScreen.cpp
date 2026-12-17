/**
 * @file main
 *
 */

/*********************
 *      INCLUDES
 *********************/
#include "MainScreen.h"
#include "backGround.h"
#include "fonts.h"
#include "guiTask.h"
#include "settings.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

// #define PADDING 30
#define ITEMHEIGHT 80 
#define ITEMWIDTH 300

#define CHECKBOXY 195

// static mainScreenVars_t vars;

//const char *cbText[NR_CHECKBOXES] = {"Verwarming", "Koeling"};
const char *cbText[NR_CHECKBOXES] = {"Warmptepomp" }; 
const bool *cbVar[NR_CHECKBOXES] = {&userSettings.heatingOn }; // &userSettings.coolingOn};

const SpinBoxDescr_t settingsScreenDescr[] = {{
												  .name = "Gewenste temperatuur:",
												  .format = "%2.1f",
												  .maxVal = 30.0,
												  .minVal = 10.0,
												  .step = 0.5,
												  .var = &userSettings.temperatureSetpoint,
											  },
											  {
												  .name = "Schermverlichting:",
												  .format = "%2.0f",
												  .maxVal = 100,
												  .minVal = 5,
												  .step = 5,
												  .var = &userSettings.backLight,
											  },
											  {
												  .name = NULL,
												  .format = NULL,
												  .maxVal = 100,
												  .minVal = 0,
												  .step = 0.1,
												  .var = NULL,
											  }};

void MainScreen::event_handler(lv_event_t *e) {
	char str[20];
	lv_event_code_t code = lv_event_get_code(e);
	lv_obj_t *obj = lv_event_get_target(e);
	bool *p = (bool *)obj->user_data;
	if (code == LV_EVENT_VALUE_CHANGED) {
		const char *txt = lv_checkbox_get_text(obj);
		*p = (lv_obj_get_state(obj) & LV_STATE_CHECKED);
		const char *state = lv_obj_get_state(obj) & LV_STATE_CHECKED ? "Checked" : "Unchecked";
		LV_LOG_USER("%s: %s", txt, state);
		//	if (obj == cb[CBHEATING]) {
		if ((void *)obj->user_data == (void *)&userSettings.heatingOn) {
			if (lv_obj_get_state(obj) & LV_STATE_CHECKED)
				lv_checkbox_set_text(obj, "Warmtepomp aan");
			else
				lv_checkbox_set_text(obj, "Warmtepomp uit");
		} else {
			if (lv_obj_get_state(obj) & LV_STATE_CHECKED)
				lv_checkbox_set_text(obj, "Koeling aan");
			else
				lv_checkbox_set_text(obj, "Koeling uit");
		}
		settingsChanged = true;

		resetScreenTimer();
	}
}

MainScreen::MainScreen() {
	screen = lv_obj_create(NULL);
	const SpinBoxDescr_t *descr = settingsScreenDescr;
	backGround = makeBackGround(screen);

	int n = -1;
	memset(spinBox, 0, sizeof(spinBox));
	do {
		n++;
		if (descr->name != NULL)
			spinBox[n] = new SpinBox(backGround, n, descr);
		descr++;
	} while ((n < (NR_SPINBOXES - 1)) && (descr->name != NULL));

	navigArrows = new NavigArrows(backGround, true, true);

	//	spinBoxTemperatuur = new SpinBox(backGround, 1, &spinBoxDescrTemperatuur);

	for (int n = 0; n < NR_CHECKBOXES; n++) {
		cb[n] = lv_checkbox_create(screen);

		// lv_obj_set_size(cb[n], 400, 40);
		lv_checkbox_set_text(cb[n], cbText[n]);
		lv_obj_add_event_cb(cb[n], event_handler, LV_EVENT_ALL, NULL);
		lv_obj_add_style(cb[n], &styleSpinButtonName, 0);
		lv_obj_set_user_data(cb[n], (void *)cbVar[n]);

		lv_coord_t box_size = 48;
		const lv_font_t *font = lv_obj_get_style_text_font(cb[n], LV_PART_MAIN);
		lv_coord_t font_h = lv_font_get_line_height(font);
		lv_coord_t pad = (box_size - font_h) / 2;
		lv_obj_set_style_pad_left(cb[n], pad, LV_PART_INDICATOR);
		lv_obj_set_style_pad_right(cb[n], pad, LV_PART_INDICATOR);
		lv_obj_set_style_pad_top(cb[n], pad, LV_PART_INDICATOR);
		lv_obj_set_style_pad_bottom(cb[n], pad, LV_PART_INDICATOR);

		lv_obj_update_layout(cb[n]);

		lv_coord_t h = lv_obj_get_height(cb[n]);

		// lv_obj_set_pos(cb[n], 30, n * (h + PADDING) + 275);  //
		lv_obj_set_pos(cb[n], 5 + n * 270, CHECKBOXY);
	}
	navigArrows = new NavigArrows(backGround, true, true);

	update();
}

void MainScreen::update(void) {

	int n = 0;
	do {
		if (spinBox[n] != NULL)
			spinBox[n]->upDate();
		else
			n = NR_SPINBOXES;
		n++;
	} while (n < NR_SPINBOXES);

	if (userSettings.heatingOn) {
		lv_obj_add_state(cb[CBHEATING], LV_STATE_CHECKED);
		lv_checkbox_set_text(cb[CBHEATING], "Warmtepomp aan");
	} else {
		lv_obj_clear_state(cb[CBHEATING], LV_STATE_CHECKED);
		lv_checkbox_set_text(cb[CBHEATING], "Warmtepomp uit");
	}

	// if (userSettings.coolingOn) {
	// 	lv_obj_add_state(cb[CBCOOLING], LV_STATE_CHECKED);
	// 	lv_checkbox_set_text(cb[CBCOOLING], "Koeling aan");
	// } else {
	// 	lv_obj_clear_state(cb[CBCOOLING], LV_STATE_CHECKED);
	// 	lv_checkbox_set_text(cb[CBCOOLING], "Koeling uit");
	// }
}

void MainScreen::show() {
	lv_scr_load(screen);
	update();
}

MainScreen::~MainScreen() {
	// TODO Auto-generated destructor stub
}

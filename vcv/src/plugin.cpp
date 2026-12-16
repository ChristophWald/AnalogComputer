#include "plugin.hpp"

Plugin* pluginInstance;
MachineBus g_bus;

void init(Plugin* p) {
	pluginInstance = p;

	p->addModel(modelRepOpSmall);
	p->addModel(modelClock);
	p->addModel(modelSummer);
	p->addModel(modelSummerIntegrator);
	p->addModel(modelDiffAmp);
	p->addModel(modelSelectorACDE);
	p->addModel(modelComparator);
	p->addModel(modelDAConverter);
	p->addModel(modelADConverter);
	p->addModel(modelOpAmp);
	p->addModel(modelFunctionGen);
	p->addModel(modelMeter);
	p->addModel(modelMultiplier);
	p->addModel(modelPotBankAC);
	p->addModel(modelPotBankDF);
	p->addModel(modelCommandPanel);
}

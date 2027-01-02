#include "vertical_filter.h"
#include "vertical_filters/four_state_filter.h"

// Bat 01/02/2027 - If you want to change a filter then go and just change a line here
static FourStateFilter chosenFilter;

VerticalFilter& activeFilter() { return chosenFilter; }

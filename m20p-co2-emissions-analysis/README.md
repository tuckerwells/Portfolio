# What Drives a Car's CO₂ Emissions?

Final project for UCLA M20P (Introduction to Computer Programming with Python), Fall 2026.

`co2_analysis.ipynb` studies how 6,281 vehicles' design features (engine size, cylinders, vehicle class, transmission and fuel type) relate to their rated CO₂ emissions. It uses pandas, NumPy and matplotlib.

**Main findings**
- Within each fuel type, CO₂ is almost exactly proportional to fuel use (r ≈ 0.99), at about 23.3 g/km for each L/100 km of gasoline.
- Engine size is the strongest design factor (r = 0.855, about 37 g/km per litre), with cylinder count close behind (r = 0.835).
- Transmission type barely matters on its own (r = −0.17).

## Running it
1. Download `CO2 Emissions_Canada.csv` from [Kaggle: CO2 Emission by Vehicles](https://www.kaggle.com/datasets/debajyotipodder/co2-emission-by-vehicles). The data comes from the Government of Canada's Fuel Consumption Ratings.
2. Put the CSV in this folder, next to the notebook.
3. Open the notebook in VS Code or Jupyter and run all cells.

`Data Description.csv` explains the dataset's column codes.

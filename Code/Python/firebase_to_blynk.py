import requests
import time


# Firebase URLs

FIREBASE_METHANE_URL = "YOUR_FIREBASE_URL/sensor/methane.json"
FIREBASE_CO_URL = "YOUR_FIREBASE_URL/sensor/co.json"
FIREBASE_TEMP_URL = "YOUR_FIREBASE_URL/sensor/temperature.json"
FIREBASE_AIR_URL = "YOUR_FIREBASE_URL/sensor/air_quality.json"
FIREBASE_LOCATION_URL = "YOUR_FIREBASE_URL/sensor/location.json"


# Blynk Token

BLYNK_AUTH = "YOUR_BLYNK_TOKEN"


def fetch_latest_value(firebase_url):

    try:

        response = requests.get(firebase_url)

        if response.status_code == 200:

            data = response.json()

            if isinstance(data, (int, float)):
                return data

        return None

    except Exception as e:

        print(e)

        return None



def send_to_blynk(value, pin):

    if value is not None:

        url = (
            "https://blynk.cloud/external/api/update?"
            f"token={BLYNK_AUTH}&{pin}={value}"
        )

        requests.get(url)



while True:

    methane = fetch_latest_value(FIREBASE_METHANE_URL)
    co = fetch_latest_value(FIREBASE_CO_URL)
    temp = fetch_latest_value(FIREBASE_TEMP_URL)
    air = fetch_latest_value(FIREBASE_AIR_URL)
    location = fetch_latest_value(FIREBASE_LOCATION_URL)


    send_to_blynk(methane,"V0")
    send_to_blynk(co,"V1")
    send_to_blynk(temp,"V2")
    send_to_blynk(air,"V3")
    send_to_blynk(location,"V4")


    time.sleep(5)
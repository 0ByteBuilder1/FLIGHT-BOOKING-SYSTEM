<template>
  <div class="page">

    <!-- TOP BAR -->
    <header class="topbar">
      <h1>Flight Booker</h1>
      <p>Your smart travel companion</p>
    </header>

    <div class="main-layout">

      <!-- BOOKING FORM (LEFT SIDE) -->
      <section class="card booking-card">
        <h2 class="section-title">Book Your Flight</h2>

        <form @submit.prevent="bookFlight" class="form">

          <div class="input-group">
            <label>Flight ID</label>
            <input v-model.number="form.flight_id" type="number" required />
          </div>

          <div class="input-group">
            <label>Full Name</label>
            <input v-model="form.name" type="text" required />
          </div>

          <div class="input-group">
            <label>Email ID</label>
            <input v-model="form.email" type="email" required />
          </div>

          <div class="input-group">
            <label>No. of Seats</label>
            <input v-model.number="form.seats" type="number" min="1" required />
          </div>

          <button type="submit" class="btn" :disabled="booking">
            Confirm Booking
          </button>
        </form>

        <p v-if="message" :class="['msg', messageType]">{{ message }}</p>
      </section>


      <!-- FLIGHT LIST (RIGHT SIDE) -->
      <section class="card flights-card">
        <h2 class="section-title">Available Flights</h2>

        <div v-if="loading" class="loading">Fetching flights...</div>

        <div v-else class="flight-grid">
          <div v-for="flight in flights" :key="flight.id" class="flight-box">

            <div class="flight-top">
              <div class="airline">{{ flight.airline }}</div>
              <div class="route">{{ flight.source }} → {{ flight.destination }}</div>
            </div>

            <div class="flight-bottom">
              <span class="tag seats">Seats: {{ flight.seats }}</span>
              <span class="tag price">₹{{ flight.price }}</span>
            </div>

          </div>
        </div>
      </section>

    </div>
  </div>
</template>

<script setup>
import { ref, onMounted } from "vue";
import axios from "axios";

const flights = ref([]);
const loading = ref(true);
const booking = ref(false);
const message = ref("");
const messageType = ref("success");

const form = ref({
  flight_id: "",
  name: "",
  email: "",
  seats: 1,
});

const fetchFlights = async () => {
  loading.value = true;
  try {
    const res = await axios.get("http://localhost:8080/flights");
    flights.value = Object.values(res.data);
  } catch (err) {
    message.value = "❌ Could not load flights.";
    messageType.value = "error";
  }
  loading.value = false;
};

const bookFlight = async () => {
  booking.value = true;
  message.value = "";
  try {
    const res = await axios.post("http://localhost:8080/book", form.value);
    if (res.status === 200) {
      message.value = "✅ Booking successful!";
      messageType.value = "success";
      form.value = { flight_id: "", name: "", email: "", seats: 1 };
      fetchFlights();
    }
  } catch (err) {
    message.value = "❌ Booking failed. Try again.";
    messageType.value = "error";
  }
  booking.value = false;
};

onMounted(fetchFlights);
</script>

<style>
/* Background */
.page {
  background: #e9f7f6;
  min-height: 100vh;
  padding: 0;
  margin: 0;
  font-family: "Inter", sans-serif;
}

/* Top Bar */
.topbar {
  background: linear-gradient(to right, #00796b, #004d40);
  padding: 35px;
  color: white;
  text-align: center;
  box-shadow: 0px 4px 12px rgba(0,0,0,0.3);
}
.topbar h1 {
  font-size: 32px;
  margin: 0;
  font-weight: 700;
}
.topbar p {
  margin-top: 8px;
  font-size: 15px;
  opacity: 0.9;
}

/* Main Layout: Form Left - Flights Right */
.main-layout {
  display: flex;
  width: 1200px;
  margin: 40px auto;
  gap: 30px;
}

/* Card Component */
.card {
  background: white;
  padding: 25px;
  border-radius: 14px;
  box-shadow: 0 4px 16px rgba(0,0,0,0.1);
}

.booking-card {
  flex: 1;
  max-width: 380px;
}
.flights-card {
  flex: 2;
}

/* Section Title */
.section-title {
  font-size: 22px;
  margin-bottom: 20px;
  color: #004d40;
}

/* Booking Form */
.form {
  display: flex;
  flex-direction: column;
  gap: 12px;
}
.input-group label {
  font-weight: 600;
}
.input-group input {
  padding: 10px;
  border-radius: 6px;
  border: 1px solid #bbb;
}

.btn {
  margin-top: 10px;
  background: #00796b;
  color: white;
  padding: 12px;
  border-radius: 8px;
  border: none;
  font-size: 16px;
  cursor: pointer;
}
.btn:disabled {
  opacity: 0.6;
}

/* Message Box */
.msg {
  margin-top: 15px;
  padding: 12px;
  border-radius: 8px;
  font-size: 14px;
}
.msg.success {
  background: #e8f5e9;
  color: #256029;
  border-left: 5px solid #43a047;
}
.msg.error {
  background: #ffebee;
  color: #b71c1c;
  border-left: 5px solid #e53935;
}

/* Flight Grid */
.flight-grid {
  display: grid;
  grid-template-columns: repeat(2, 1fr);
  gap: 18px;
}

.flight-box {
  background: #f4ffff;
  padding: 18px;
  border-radius: 12px;
  border-left: 6px solid #00796b;
  box-shadow: 0 3px 12px rgba(0,0,0,0.08);
}

.flight-top .airline {
  font-size: 18px;
  font-weight: 700;
  color: #004d40;
}
.flight-top .route {
  font-size: 14px;
  color: #555;
  margin-top: 3px;
}

.flight-bottom {
  margin-top: 10px;
  display: flex;
  justify-content: space-between;
}

.tag {
  padding: 5px 10px;
  border-radius: 6px;
  font-size: 13px;
}
.seats {
  background: #e0f2f1;
  color: #004d40;
}
.price {
  background: #fff3cd;
  color: #795548;
}
</style>

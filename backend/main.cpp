#include "crow_all.h"
#include "sqlite3.h"
#include <iostream>

int main() {
    crow::App<crow::CORSHandler> app;
    
    // Configure CORS
    auto& cors = app.get_middleware<crow::CORSHandler>();
    cors.global()
        .origin("*")
        .methods("GET"_method, "POST"_method, "OPTIONS"_method)
        .headers("Content-Type", "Accept");

    sqlite3 *db;

    // Open DB
    if (sqlite3_open("flights.db", &db)) {
        std::cerr << "Error opening DB: " << sqlite3_errmsg(db) << std::endl;
        return 1;
    }
    std::cout << "[SERVER] Database opened: flights.db\n";

    // ROOT
    CROW_ROUTE(app, "/")
    ([](){
        return "Flight Booking API Running";
    });

    // GET /flights
    CROW_ROUTE(app, "/flights")
    ([db](){
        crow::json::wvalue data;
        sqlite3_stmt* stmt;

        std::string sql = "SELECT id, airline, source, destination, departure, arrival, seats, price FROM flights;";
        sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, 0);

        int i = 0;
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            data[i]["id"] = sqlite3_column_int(stmt, 0);
            data[i]["airline"] = (const char*)sqlite3_column_text(stmt, 1);
            data[i]["source"] = (const char*)sqlite3_column_text(stmt, 2);
            data[i]["destination"] = (const char*)sqlite3_column_text(stmt, 3);
            data[i]["departure"] = (const char*)sqlite3_column_text(stmt, 4);
            data[i]["arrival"] = (const char*)sqlite3_column_text(stmt, 5);
            data[i]["seats"] = sqlite3_column_int(stmt, 6);
            data[i]["price"] = sqlite3_column_int(stmt, 7);
            i++;
        }

        sqlite3_finalize(stmt);
        return crow::response(data);
    });

    // POST /book
    // POST /book - Enhanced with booking record
CROW_ROUTE(app, "/book").methods("POST"_method)
([db](const crow::request& req){
    auto body = crow::json::load(req.body);
    if (!body) {
        crow::json::wvalue error;
        error["success"] = false;
        error["message"] = "Invalid JSON";
        return crow::response(400, error);
    }

    try {
        int flight_id = body["flight_id"].i();
        int seats = body["seats"].i();
        std::string name = body["name"].s();
        std::string email = body["email"].s();

        // Validate inputs
        if (seats <= 0) {
            crow::json::wvalue error;
            error["success"] = false;
            error["message"] = "Invalid number of seats";
            return crow::response(400, error);
        }

        // Start transaction
        sqlite3_exec(db, "BEGIN TRANSACTION", 0, 0, 0);

        // Step 1: Check flight availability and get price
        sqlite3_stmt* check_stmt;
        std::string check_sql = "SELECT seats, price FROM flights WHERE id = ?";
        sqlite3_prepare_v2(db, check_sql.c_str(), -1, &check_stmt, 0);
        sqlite3_bind_int(check_stmt, 1, flight_id);

        int available_seats = 0;
        int price_per_seat = 0;

        if (sqlite3_step(check_stmt) == SQLITE_ROW) {
            available_seats = sqlite3_column_int(check_stmt, 0);
            price_per_seat = sqlite3_column_int(check_stmt, 1);
        } else {
            sqlite3_finalize(check_stmt);
            sqlite3_exec(db, "ROLLBACK", 0, 0, 0);
            crow::json::wvalue error;
            error["success"] = false;
            error["message"] = "Flight not found";
            return crow::response(404, error);
        }
        sqlite3_finalize(check_stmt);

        // Check if enough seats available
        if (available_seats < seats) {
            sqlite3_exec(db, "ROLLBACK", 0, 0, 0);
            crow::json::wvalue error;
            error["success"] = false;
            error["message"] = "Not enough seats available";
            error["available_seats"] = available_seats;
            return crow::response(400, error);
        }

        // Step 2: Update flight seats
        sqlite3_stmt* update_stmt;
        std::string update_sql = "UPDATE flights SET seats = seats - ? WHERE id = ?";
        sqlite3_prepare_v2(db, update_sql.c_str(), -1, &update_stmt, 0);
        sqlite3_bind_int(update_stmt, 1, seats);
        sqlite3_bind_int(update_stmt, 2, flight_id);

        int update_result = sqlite3_step(update_stmt);
        sqlite3_finalize(update_stmt);

        if (update_result != SQLITE_DONE) {
            sqlite3_exec(db, "ROLLBACK", 0, 0, 0);
            crow::json::wvalue error;
            error["success"] = false;
            error["message"] = "Failed to update flight seats";
            return crow::response(500, error);
        }

        // Step 3: Insert booking record
        sqlite3_stmt* insert_stmt;
        std::string insert_sql = "INSERT INTO bookings (flight_id, passenger_name, passenger_email, seats_booked, total_price) VALUES (?, ?, ?, ?, ?)";
        sqlite3_prepare_v2(db, insert_sql.c_str(), -1, &insert_stmt, 0);
        
        int total_price = price_per_seat * seats;
        
        sqlite3_bind_int(insert_stmt, 1, flight_id);
        sqlite3_bind_text(insert_stmt, 2, name.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(insert_stmt, 3, email.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(insert_stmt, 4, seats);
        sqlite3_bind_int(insert_stmt, 5, total_price);

        int insert_result = sqlite3_step(insert_stmt);
        int booking_id = sqlite3_last_insert_rowid(db);
        sqlite3_finalize(insert_stmt);

        if (insert_result != SQLITE_DONE) {
            sqlite3_exec(db, "ROLLBACK", 0, 0, 0);
            crow::json::wvalue error;
            error["success"] = false;
            error["message"] = "Failed to create booking record";
            return crow::response(500, error);
        }

        // Commit transaction
        sqlite3_exec(db, "COMMIT", 0, 0, 0);

        // Return success response
        crow::json::wvalue response;
        response["success"] = true;
        response["message"] = "Booking successful";
        response["booking_id"] = booking_id;
        response["passenger_name"] = name;
        response["seats_booked"] = seats;
        response["total_price"] = total_price;

        return crow::response(200, response);

    } catch (const std::exception& e) {
        sqlite3_exec(db, "ROLLBACK", 0, 0, 0);
        crow::json::wvalue error;
        error["success"] = false;
        error["message"] = "Server error";
        return crow::response(500, error);
    }
});

// GET /bookings - View all bookings
CROW_ROUTE(app, "/bookings")
([db](){
    crow::json::wvalue data;
    sqlite3_stmt* stmt;

    std::string sql = R"(
        SELECT 
            b.booking_id,
            b.flight_id,
            f.airline,
            f.source,
            f.destination,
            b.passenger_name,
            b.passenger_email,
            b.seats_booked,
            b.total_price,
            b.booking_date
        FROM bookings b
        JOIN flights f ON b.flight_id = f.id
        ORDER BY b.booking_date DESC
    )";

    sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, 0);

    int i = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        data[i]["booking_id"] = sqlite3_column_int(stmt, 0);
        data[i]["flight_id"] = sqlite3_column_int(stmt, 1);
        data[i]["airline"] = (const char*)sqlite3_column_text(stmt, 2);
        data[i]["source"] = (const char*)sqlite3_column_text(stmt, 3);
        data[i]["destination"] = (const char*)sqlite3_column_text(stmt, 4);
        data[i]["passenger_name"] = (const char*)sqlite3_column_text(stmt, 5);
        data[i]["passenger_email"] = (const char*)sqlite3_column_text(stmt, 6);
        data[i]["seats_booked"] = sqlite3_column_int(stmt, 7);
        data[i]["total_price"] = sqlite3_column_int(stmt, 8);
        data[i]["booking_date"] = (const char*)sqlite3_column_text(stmt, 9);
        i++;
    }

    sqlite3_finalize(stmt);
    return crow::response(data);
});

// GET /bookings/:id - View specific booking
CROW_ROUTE(app, "/bookings/<int>")
([db](int booking_id){
    sqlite3_stmt* stmt;

    std::string sql = R"(
        SELECT 
            b.booking_id,
            b.flight_id,
            f.airline,
            f.source,
            f.destination,
            f.departure,
            f.arrival,
            b.passenger_name,
            b.passenger_email,
            b.seats_booked,
            b.total_price,
            b.booking_date
        FROM bookings b
        JOIN flights f ON b.flight_id = f.id
        WHERE b.booking_id = ?
    )";

    sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, 0);
    sqlite3_bind_int(stmt, 1, booking_id);

    if (sqlite3_step(stmt) == SQLITE_ROW) {
        crow::json::wvalue data;
        data["booking_id"] = sqlite3_column_int(stmt, 0);
        data["flight_id"] = sqlite3_column_int(stmt, 1);
        data["airline"] = (const char*)sqlite3_column_text(stmt, 2);
        data["source"] = (const char*)sqlite3_column_text(stmt, 3);
        data["destination"] = (const char*)sqlite3_column_text(stmt, 4);
        data["departure"] = (const char*)sqlite3_column_text(stmt, 5);
        data["arrival"] = (const char*)sqlite3_column_text(stmt, 6);
        data["passenger_name"] = (const char*)sqlite3_column_text(stmt, 7);
        data["passenger_email"] = (const char*)sqlite3_column_text(stmt, 8);
        data["seats_booked"] = sqlite3_column_int(stmt, 9);
        data["total_price"] = sqlite3_column_int(stmt, 10);
        data["booking_date"] = (const char*)sqlite3_column_text(stmt, 11);
        
        sqlite3_finalize(stmt);
        return crow::response(data);
    }

    sqlite3_finalize(stmt);
    crow::json::wvalue error;
    error["error"] = "Booking not found";
    return crow::response(404, error);
});

// GET /admin/dashboard - Admin dashboard with statistics
CROW_ROUTE(app, "/admin/dashboard")
([db](){
    crow::json::wvalue dashboard;
    sqlite3_stmt* stmt;
    
    // Total bookings
    sqlite3_prepare_v2(db, "SELECT COUNT(*) FROM bookings", -1, &stmt, 0);
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        dashboard["total_bookings"] = sqlite3_column_int(stmt, 0);
    }
    sqlite3_finalize(stmt);
    
    // Total revenue
    sqlite3_prepare_v2(db, "SELECT SUM(total_price) FROM bookings", -1, &stmt, 0);
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        dashboard["total_revenue"] = sqlite3_column_int(stmt, 0);
    }
    sqlite3_finalize(stmt);
    
    // Total seats booked
    sqlite3_prepare_v2(db, "SELECT SUM(seats_booked) FROM bookings", -1, &stmt, 0);
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        dashboard["total_seats_booked"] = sqlite3_column_int(stmt, 0);
    }
    sqlite3_finalize(stmt);
    
    // Available seats
    sqlite3_prepare_v2(db, "SELECT SUM(seats) FROM flights", -1, &stmt, 0);
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        dashboard["available_seats"] = sqlite3_column_int(stmt, 0);
    }
    sqlite3_finalize(stmt);
    
    return crow::response(dashboard);
});

    std::cout << "[SERVER] Running on http://localhost:8080\n";
    app.port(8080).multithreaded().run();

    sqlite3_close(db);
    return 0;
}